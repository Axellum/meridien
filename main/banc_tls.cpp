#include "banc_tls.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/cipher.h"
#include "mbedtls/ecdh.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/gcm.h"
#include "mbedtls/md.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "mbedtls/x509_crt.h"

#include "banc_tls_certificats.h"
#include "http_commun.h"

// Pourquoi ce banc (10/12/2026) : le rétroéclairage de la 7B dépasse son maximum pendant ≈ 1 requête HTTPS sur 10, et une rafale de
// 5 254 requêtes HTTP locales SANS TLS n'a donné aucun flash : le trafic Wi-Fi seul ne suffit pas. Reste le calcul de la poignée de
// main. Chaque essai répète UN calcul en rafales (≈ 250 ms de calcul, 250 ms de repos, comme une poignée de main toutes les demi-
// secondes : autant de débuts et de fins de calcul que possible) pendant 40 s, pour voir lequel fait flasher la dalle.
//
// Calculs d'une poignée de main avec Vigie (TLS 1.2, ECDHE-ECDSA-AES128-GCM-SHA256, relu par openssl le 10/12/2026) : chaîne
// feuille P-256 ← YE1 (P-384) ← Root YE (P-384) ← ISRG Root X2 (P-384) contresignée par ISRG Root X1 (RSA-4096), soit trois
// vérifications ECDSA P-384 et une RSA-4096 ; signature de l'échange de clé en ECDSA P-256 ; ECDH (X25519 ou P-256) ; AES-GCM et
// SHA-256 pour les messages. Le géocodage (Open-Meteo) n'a que du RSA (2048 et 4096) : il flashait bien moins le 27/11 (1/41
// contre 4/14 pour Vigie). Sur cette build : accélérateurs AES, GCM, SHA, MPI (RSA), ECC et vérification ECDSA actifs.

namespace ecran {

namespace {

const char *TAG = "banc_tls";

constexpr int64_t kDureeEssaiUs = 40LL * 1000 * 1000;
constexpr int64_t kDureeRafaleUs = 250LL * 1000;
constexpr uint32_t kPauseMs = 250;
constexpr uint32_t kPileTache =
    12288; // une poignée de main TLS dans cette tâche (essai « https ») : comme le géocodage
constexpr UBaseType_t kPrioriteTache = 1;
constexpr std::size_t kTailleBloc =
    4096; // un enregistrement TLS de la carte fait au plus 16 Ko en entrée, 4 Ko en sortie

enum class Essai : uint8_t { Https, ChaineVigie, ChaineGeo, P384, Rsa4096, P256, EcdhP256, X25519, Aes, Sha, Cpu };

struct Entree {
    const char *commande;
    Essai essai;
    const char *description;
};

constexpr Entree kEssais[] = {
    {"tls_https", Essai::Https, "vraie requête HTTPS vers Vigie (/robots.txt) : réseau et calculs ensemble"},
    {"tls_vigie", Essai::ChaineVigie, "vérification de la chaîne de Vigie (3 ECDSA P-384 + 1 RSA-4096), sans réseau"},
    {"tls_geo", Essai::ChaineGeo, "vérification de la chaîne du géocodage (RSA-2048 et RSA-4096), sans réseau"},
    {"tls_p384", Essai::P384, "une vérification ECDSA P-384 (YE1 signé par Root YE)"},
    {"tls_rsa", Essai::Rsa4096, "une vérification RSA-4096 (ISRG Root X2 signé par X1)"},
    {"tls_p256", Essai::P256, "une vérification ECDSA P-256 (comme la signature de l'échange de clé)"},
    {"tls_ecdh", Essai::EcdhP256, "un échange ECDH P-256 (deux multiplications de point)"},
    {"tls_x25519", Essai::X25519, "un échange ECDH X25519 (logiciel)"},
    {"tls_aes", Essai::Aes, "chiffrement AES-128-GCM de 4 Ko (tampons en PSRAM comme les enregistrements TLS)"},
    {"tls_sha", Essai::Sha, "SHA-256 de 4 Ko"},
    {"tls_cpu", Essai::Cpu, "calcul entier sans chiffrement (témoin du processeur seul)"},
};

volatile bool g_en_cours = false;
volatile bool g_arreter = false;

int aleatoire(void *, unsigned char *sortie, std::size_t n) {
    esp_fill_random(sortie, n);
    return 0;
}

struct Compte {
    uint32_t ops = 0;
    uint32_t echecs = 0;
    uint32_t rafales = 0;
    int premier_echec = 0;
    int64_t calcul_us = 0;
};

// Répète `pas` (rend 0 si l'opération a réussi) en rafales jusqu'à la fin de l'essai ou « tls_stop ».
template <typename Pas> Compte tourner(Pas &&pas) {
    Compte c;
    const int64_t debut = esp_timer_get_time();
    while (!g_arreter && esp_timer_get_time() - debut < kDureeEssaiUs) {
        const int64_t debut_rafale = esp_timer_get_time();
        ++c.rafales;
        do {
            const int64_t t0 = esp_timer_get_time();
            const int r = pas();
            c.calcul_us += esp_timer_get_time() - t0;
            if (r == 0) {
                ++c.ops;
            } else {
                if (c.echecs == 0) {
                    c.premier_echec = r;
                }
                ++c.echecs;
            }
        } while (!g_arreter && esp_timer_get_time() - debut_rafale < kDureeRafaleUs);
        vTaskDelay(pdMS_TO_TICKS(kPauseMs));
    }
    return c;
}

// Empreinte du corps signé d'un certificat, avec l'algorithme de sa signature (pour refaire la vérification par son parent).
bool empreinte(const mbedtls_x509_crt *enfant, unsigned char *sortie, std::size_t *taille) {
    const mbedtls_md_info_t *md = mbedtls_md_info_from_type(enfant->MBEDTLS_PRIVATE(sig_md));
    if (md == nullptr || mbedtls_md(md, enfant->tbs.p, enfant->tbs.len, sortie) != 0) {
        return false;
    }
    *taille = mbedtls_md_get_size(md);
    return true;
}

Compte essai_chaine(const char *pem, std::size_t taille_pem) {
    Compte c;
    mbedtls_x509_crt chaine;
    mbedtls_x509_crt racine;
    mbedtls_x509_crt_init(&chaine);
    mbedtls_x509_crt_init(&racine);
    int r = mbedtls_x509_crt_parse(&chaine, reinterpret_cast<const unsigned char *>(pem), taille_pem);
    if (r == 0) {
        r = mbedtls_x509_crt_parse(&racine, reinterpret_cast<const unsigned char *>(banc_tls_certificats::kRacineX1),
                                   sizeof(banc_tls_certificats::kRacineX1));
    }
    if (r != 0) {
        ESP_LOGE(TAG, "certificats illisibles : -0x%04x", static_cast<unsigned>(-r));
        c.echecs = 1;
        c.premier_echec = r;
    } else {
        uint32_t drapeaux_vus = 0;
        c = tourner([&]() {
            uint32_t drapeaux = 0;
            const int v = mbedtls_x509_crt_verify(&chaine, &racine, nullptr, nullptr, &drapeaux, nullptr, nullptr);
            drapeaux_vus |= drapeaux;
            return v;
        });
        if (drapeaux_vus != 0) {
            ESP_LOGW(TAG, "drapeaux de vérification vus : 0x%08x", static_cast<unsigned>(drapeaux_vus));
        }
    }
    mbedtls_x509_crt_free(&chaine);
    mbedtls_x509_crt_free(&racine);
    return c;
}

// Vérifie en boucle la signature du certificat de rang `rang_enfant` de la chaîne de Vigie (0 = feuille) par la clé de son parent :
// le certificat suivant de la chaîne, ou la racine X1 quand `par_x1`.
Compte essai_signature(int rang_enfant, bool par_x1) {
    Compte c;
    mbedtls_x509_crt chaine;
    mbedtls_x509_crt racine;
    mbedtls_x509_crt_init(&chaine);
    mbedtls_x509_crt_init(&racine);
    int r = mbedtls_x509_crt_parse(&chaine, reinterpret_cast<const unsigned char *>(banc_tls_certificats::kChaineVigie),
                                   sizeof(banc_tls_certificats::kChaineVigie));
    if (r == 0) {
        r = mbedtls_x509_crt_parse(&racine, reinterpret_cast<const unsigned char *>(banc_tls_certificats::kRacineX1),
                                   sizeof(banc_tls_certificats::kRacineX1));
    }
    mbedtls_x509_crt *enfant = &chaine;
    for (int i = 0; r == 0 && i < rang_enfant && enfant != nullptr; ++i) {
        enfant = enfant->next;
    }
    mbedtls_x509_crt *parent = par_x1 ? &racine : (enfant != nullptr ? enfant->next : nullptr);
    unsigned char h[MBEDTLS_MD_MAX_SIZE];
    std::size_t taille_h = 0;
    if (r != 0 || enfant == nullptr || parent == nullptr || !empreinte(enfant, h, &taille_h)) {
        ESP_LOGE(TAG, "préparation de la signature impossible (-0x%04x)", static_cast<unsigned>(-r));
        c.echecs = 1;
        c.premier_echec = r != 0 ? r : -1;
    } else {
        c = tourner([&]() {
            return mbedtls_pk_verify(&parent->pk, enfant->MBEDTLS_PRIVATE(sig_md), h, taille_h,
                                     enfant->MBEDTLS_PRIVATE(sig).p, enfant->MBEDTLS_PRIVATE(sig).len);
        });
    }
    mbedtls_x509_crt_free(&chaine);
    mbedtls_x509_crt_free(&racine);
    return c;
}

Compte essai_p256() {
    Compte c;
    mbedtls_ecdsa_context cle;
    mbedtls_ecdsa_init(&cle);
    unsigned char h[32];
    esp_fill_random(h, sizeof(h));
    unsigned char sig[MBEDTLS_ECDSA_MAX_LEN];
    std::size_t taille_sig = 0;
    int r = mbedtls_ecdsa_genkey(&cle, MBEDTLS_ECP_DP_SECP256R1, aleatoire, nullptr);
    if (r == 0) {
        r = mbedtls_ecdsa_write_signature(&cle, MBEDTLS_MD_SHA256, h, sizeof(h), sig, sizeof(sig), &taille_sig,
                                          aleatoire, nullptr);
    }
    if (r != 0) {
        ESP_LOGE(TAG, "clé ou signature P-256 impossible : -0x%04x", static_cast<unsigned>(-r));
        c.echecs = 1;
        c.premier_echec = r;
    } else {
        c = tourner([&]() { return mbedtls_ecdsa_read_signature(&cle, h, sizeof(h), sig, taille_sig); });
    }
    mbedtls_ecdsa_free(&cle);
    return c;
}

Compte essai_ecdh(mbedtls_ecp_group_id courbe) {
    Compte c;
    mbedtls_ecp_group groupe;
    mbedtls_mpi d_pair, d, z;
    mbedtls_ecp_point q_pair, q;
    mbedtls_ecp_group_init(&groupe);
    mbedtls_mpi_init(&d_pair);
    mbedtls_mpi_init(&d);
    mbedtls_mpi_init(&z);
    mbedtls_ecp_point_init(&q_pair);
    mbedtls_ecp_point_init(&q);
    int r = mbedtls_ecp_group_load(&groupe, courbe);
    if (r == 0) {
        r = mbedtls_ecdh_gen_public(&groupe, &d_pair, &q_pair, aleatoire, nullptr); // la clé « du serveur », une fois
    }
    if (r != 0) {
        ESP_LOGE(TAG, "courbe ECDH impossible : -0x%04x", static_cast<unsigned>(-r));
        c.echecs = 1;
        c.premier_echec = r;
    } else {
        // Comme le client TLS : une clé éphémère, puis le secret partagé avec la clé du serveur.
        c = tourner([&]() {
            int v = mbedtls_ecdh_gen_public(&groupe, &d, &q, aleatoire, nullptr);
            if (v == 0) {
                v = mbedtls_ecdh_compute_shared(&groupe, &z, &q_pair, &d, aleatoire, nullptr);
            }
            return v;
        });
    }
    mbedtls_ecp_point_free(&q);
    mbedtls_ecp_point_free(&q_pair);
    mbedtls_mpi_free(&z);
    mbedtls_mpi_free(&d);
    mbedtls_mpi_free(&d_pair);
    mbedtls_ecp_group_free(&groupe);
    return c;
}

Compte essai_aes() {
    Compte c;
    auto *entree = static_cast<unsigned char *>(heap_caps_malloc(kTailleBloc, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    auto *sortie = static_cast<unsigned char *>(heap_caps_malloc(kTailleBloc, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    unsigned char cle[16];
    unsigned char iv[12];
    unsigned char etiquette[16];
    esp_fill_random(cle, sizeof(cle));
    esp_fill_random(iv, sizeof(iv));
    int r = (entree == nullptr || sortie == nullptr) ? -1 : 0;
    if (r == 0) {
        esp_fill_random(entree, kTailleBloc);
        r = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, cle, 128);
    }
    if (r != 0) {
        ESP_LOGE(TAG, "AES-GCM impossible : %d", r);
        c.echecs = 1;
        c.premier_echec = r;
    } else {
        c = tourner([&]() {
            return mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, kTailleBloc, iv, sizeof(iv), nullptr, 0, entree,
                                             sortie, sizeof(etiquette), etiquette);
        });
    }
    mbedtls_gcm_free(&gcm);
    heap_caps_free(entree);
    heap_caps_free(sortie);
    return c;
}

Compte essai_sha() {
    Compte c;
    auto *bloc = static_cast<unsigned char *>(heap_caps_malloc(kTailleBloc, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (bloc == nullptr) {
        c.echecs = 1;
        c.premier_echec = -1;
        return c;
    }
    esp_fill_random(bloc, kTailleBloc);
    unsigned char empreinte_sha[32];
    c = tourner([&]() { return mbedtls_sha256(bloc, kTailleBloc, empreinte_sha, 0); });
    heap_caps_free(bloc);
    return c;
}

volatile uint32_t g_puits = 0; // empêche le compilateur de supprimer le calcul témoin

Compte essai_cpu() {
    return tourner([]() {
        uint32_t a = esp_random();
        for (int i = 0; i < 200000; ++i) {
            a = a * 1664525U + 1013904223U;
        }
        g_puits = a;
        return 0;
    });
}

bool lire_corps(std::string_view, void *) { return true; }

Compte essai_https() {
    client_http::Requete requete;
    requete.adresse = "https://vigie.auxfilsdesidees.fr/robots.txt";
    requete.user_agent = "Meridien/ESP32-P4 (banc TLS)";
    requete.accept = "text/plain";
    requete.delai_ms = 10000;
    requete.taille_max = 4096;
    requete.attente_verrou_tls_ms = 15000;
    return tourner([&]() {
        const client_http::Reponse rep = client_http::obtenir(requete, lire_corps, nullptr);
        return rep.issue == client_http::Issue::Ok ? 0 : 100 + static_cast<int>(rep.issue);
    });
}

Compte executer(Essai essai) {
    switch (essai) {
    case Essai::Https:
        return essai_https();
    case Essai::ChaineVigie:
        return essai_chaine(banc_tls_certificats::kChaineVigie, sizeof(banc_tls_certificats::kChaineVigie));
    case Essai::ChaineGeo:
        return essai_chaine(banc_tls_certificats::kChaineGeocodage, sizeof(banc_tls_certificats::kChaineGeocodage));
    case Essai::P384:
        return essai_signature(1, false); // YE1 (rang 1) signé par Root YE (rang 2) : ECDSA P-384
    case Essai::Rsa4096:
        return essai_signature(3, true); // ISRG Root X2 contresignée (rang 3) par la racine X1 : RSA-4096
    case Essai::P256:
        return essai_p256();
    case Essai::EcdhP256:
        return essai_ecdh(MBEDTLS_ECP_DP_SECP256R1);
    case Essai::X25519:
        return essai_ecdh(MBEDTLS_ECP_DP_CURVE25519);
    case Essai::Aes:
        return essai_aes();
    case Essai::Sha:
        return essai_sha();
    case Essai::Cpu:
        return essai_cpu();
    }
    return {};
}

void tache_banc(void *arg) {
    const auto *entree = static_cast<const Entree *>(arg);
    ESP_LOGI(TAG, "BANC_TLS debut essai=%s : %s ; rafales de %d ms toutes les %d ms pendant %d s", entree->commande,
             entree->description, static_cast<int>(kDureeRafaleUs / 1000),
             static_cast<int>(kDureeRafaleUs / 1000 + kPauseMs), static_cast<int>(kDureeEssaiUs / 1000000));
    const int64_t debut = esp_timer_get_time();
    const Compte c = executer(entree->essai);
    const int64_t duree_ms = (esp_timer_get_time() - debut) / 1000;
    const uint32_t us_par_op = c.ops > 0 ? static_cast<uint32_t>(c.calcul_us / c.ops) : 0;
    ESP_LOGI(TAG,
             "BANC_TLS fin essai=%s ops=%u echecs=%u premier_echec=%d rafales=%u us_par_op=%u calcul_ms=%u duree_ms=%u "
             "interne_libre=%u%s",
             entree->commande, static_cast<unsigned>(c.ops), static_cast<unsigned>(c.echecs), c.premier_echec,
             static_cast<unsigned>(c.rafales), static_cast<unsigned>(us_par_op),
             static_cast<unsigned>(c.calcul_us / 1000), static_cast<unsigned>(duree_ms),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), g_arreter ? " (arrêté)" : "");
    g_arreter = false;
    g_en_cours = false;
    vTaskDelete(nullptr);
}

} // namespace

bool banc_tls_lancer(const char *ligne) {
    if (std::strcmp(ligne, "tls_stop") == 0) {
        g_arreter = g_en_cours;
        ESP_LOGI(TAG, "BANC_TLS arrêt demandé%s", g_en_cours ? "" : " (aucun essai en cours)");
        return true;
    }
    if (std::strcmp(ligne, "tls_liste") == 0) {
        for (const Entree &e : kEssais) {
            ESP_LOGI(TAG, "BANC_TLS essai %s : %s", e.commande, e.description);
        }
        return true;
    }
    for (const Entree &e : kEssais) {
        if (std::strcmp(ligne, e.commande) != 0) {
            continue;
        }
        if (g_en_cours) {
            ESP_LOGW(TAG, "BANC_TLS refusé : un essai tourne déjà (tls_stop pour l'arrêter)");
            return true;
        }
        g_en_cours = true;
        g_arreter = false;
        if (xTaskCreate(tache_banc, "banc_tls", kPileTache, const_cast<Entree *>(&e), kPrioriteTache, nullptr) !=
            pdPASS) {
            g_en_cours = false;
            ESP_LOGE(TAG, "BANC_TLS tâche impossible à créer (mémoire interne)");
        }
        return true;
    }
    return false;
}

} // namespace ecran
