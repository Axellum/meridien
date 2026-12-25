// Tests du noyau pur : la garde du Wi-Fi (garde_wifi.hpp). Quand elle relance une connexion muette, et quand elle se tait.
// L'exécution sur la carte (esp_wifi, minuteurs) n'est PAS couverte ici.
#include <cstdint>

#include "ecran/garde_wifi.hpp"
#include "mini.hpp"

namespace w = ecran::wifi;

namespace {

// Un banc qui fait passer le temps par pas d'une période et compte les relances.
struct Banc {
    w::Garde g{};
    w::VueGarde v{};
    std::int64_t t = 1000;
    int relances = 0;
    std::int64_t derniere = -1;

    constexpr void passer() {
        t += w::PERIODE_GARDE_MS;
        const w::SortieGarde s = w::garde_passage(g, v, t);
        g = s.etat;
        if (s.relancer) {
            ++relances;
            derniere = t;
        }
    }
    constexpr void pendant(std::int64_t ms) {
        for (std::int64_t fin = t + ms; t < fin;) {
            passer();
        }
    }
    // Jusqu'à la relance n° `n`, au plus 100 passages (25 min) : une garde muette fait échouer le test au lieu de le bloquer.
    constexpr bool jusqu_a(int n) {
        for (int i = 0; i < 100 && relances < n; ++i) {
            passer();
        }
        return relances == n;
    }
};

constexpr Banc sans_adresse() {
    Banc b;
    b.v.reseau_connu = true;
    b.v.associe = true;
    return b;
}

constexpr int en_ligne_elle_se_tait() {
    Banc b = sans_adresse();
    b.v.adresse = true;
    b.pendant(86400000);
    VERIFIER(b.relances == 0);
    return 0;
}

constexpr int associe_sans_adresse_relance_apres_le_silence() {
    Banc b = sans_adresse();
    b.passer(); // premier passage hors ligne : le décompte part d'ici
    const std::int64_t debut = b.t;
    b.pendant(w::SILENCE_MS - w::PERIODE_GARDE_MS);
    VERIFIER(b.relances == 0);
    b.passer();
    VERIFIER(b.relances == 1 && b.derniere - debut == w::SILENCE_MS);
    return 0;
}

constexpr int tentative_muette_relancee_aussi() {
    Banc b = sans_adresse();
    b.v.associe = false; // esp_wifi_connect() accepté, puis plus aucun événement
    b.pendant(w::SILENCE_MS + 2 * w::PERIODE_GARDE_MS);
    VERIFIER(b.relances == 1);
    return 0;
}

// Box éteinte toute la nuit : chaque tentative ratée fait avancer le compteur, la boucle normale vit, la garde ne s'en mêle pas.
constexpr int box_eteinte_la_boucle_normale_suffit() {
    Banc b = sans_adresse();
    b.v.associe = false;
    for (int i = 0; i < 2000; ++i) {
        ++b.v.coupures;
        b.passer();
    }
    VERIFIER(b.relances == 0);
    return 0;
}

constexpr int une_association_compte_comme_un_signe() {
    Banc b = sans_adresse();
    b.v.associe = false;
    b.pendant(w::SILENCE_MS - w::PERIODE_GARDE_MS);
    b.v.associe = true; // associé : laisser à la box le temps de donner une adresse
    b.pendant(w::SILENCE_MS);
    VERIFIER(b.relances == 0);
    b.passer();
    VERIFIER(b.relances == 1);
    return 0;
}

constexpr int l_attente_double_puis_plafonne() {
    Banc b = sans_adresse();
    std::int64_t avant = 0;
    constexpr std::int64_t attendu[] = {180000, 360000, 600000, 600000};
    VERIFIER(b.jusqu_a(1));
    for (const std::int64_t ecart : attendu) {
        avant = b.derniere;
        VERIFIER(b.jusqu_a(b.relances + 1));
        VERIFIER(b.derniere - avant == ecart);
    }
    return 0;
}

// La relance elle-même provoque une coupure puis une nouvelle association : ces signes ne doivent pas ramener l'attente au départ.
constexpr int la_coupure_de_la_relance_ne_remet_pas_l_attente_a_zero() {
    Banc b = sans_adresse();
    VERIFIER(b.jusqu_a(1));
    ++b.v.coupures;
    b.passer();
    const std::int64_t repart = b.t;
    VERIFIER(b.jusqu_a(2));
    VERIFIER(b.derniere - repart == 2 * w::SILENCE_MS);
    return 0;
}

constexpr int une_adresse_remet_tout_a_zero() {
    Banc b = sans_adresse();
    b.pendant(3600000);
    VERIFIER(b.relances > 3);
    b.v.adresse = true;
    b.passer();
    b.v.adresse = false; // adresse perdue, toujours associé
    const int n = b.relances;
    b.passer();
    const std::int64_t debut = b.t;
    VERIFIER(b.jusqu_a(n + 1));
    VERIFIER(b.derniere - debut == w::SILENCE_MS);
    return 0;
}

// Essai d'un nouveau réseau ou recherche : la garde n'interrompt personne et repart de zéro ensuite.
constexpr int elle_n_interrompt_ni_essai_ni_recherche() {
    Banc b = sans_adresse();
    b.pendant(w::SILENCE_MS - w::PERIODE_GARDE_MS);
    b.v.occupe = true;
    b.pendant(3600000);
    VERIFIER(b.relances == 0);
    b.v.occupe = false;
    b.pendant(w::SILENCE_MS);
    VERIFIER(b.relances == 0);
    b.passer();
    VERIFIER(b.relances == 1);
    return 0;
}

constexpr int sans_reseau_connu_elle_se_tait() {
    Banc b = sans_adresse();
    b.v.reseau_connu = false; // appareil neuf
    b.pendant(3600000);
    VERIFIER(b.relances == 0);
    return 0;
}

constexpr int delais_raisonnables() {
    VERIFIER(w::SILENCE_MS >= 60000 && w::SILENCE_MAX_MS <= 900000);
    VERIFIER(w::PERIODE_GARDE_MS * 4 <= w::SILENCE_MS);
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(en_ligne_elle_se_tait)                                                                                           \
    X(associe_sans_adresse_relance_apres_le_silence)                                                                   \
    X(tentative_muette_relancee_aussi)                                                                                 \
    X(box_eteinte_la_boucle_normale_suffit)                                                                            \
    X(une_association_compte_comme_un_signe)                                                                           \
    X(l_attente_double_puis_plafonne)                                                                                  \
    X(la_coupure_de_la_relance_ne_remet_pas_l_attente_a_zero)                                                          \
    X(une_adresse_remet_tout_a_zero)                                                                                   \
    X(elle_n_interrompt_ni_essai_ni_recherche)                                                                         \
    X(sans_reseau_connu_elle_se_tait)                                                                                  \
    X(delais_raisonnables)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
