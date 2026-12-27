// Noyau pur : ce que la PASTILLE de l'écran principal dit d'une alerte officielle en vigueur. C++17 standard, aucun include ESP-IDF ni
// LVGL, aucune allocation, évaluable à la compilation (test/host/test_vigie_bandeau.cpp). S'appuie sur vigie_vue.hpp (quelles alertes
// sont en vigueur) et vigie_textes.hpp (les mots de Vigie quand l'émetteur n'a rien dit de dessinable).
//
// La pastille ne parle que de l'alerte la PLUS GRAVE en vigueur (vigie::Vue::indices[0]) ; les autres sont comptées (`autres`, « +2 ») et
// lues sur la page des alertes, qu'un appui sur la pastille ouvre. Elle n'existe QUE quand une alerte est en vigueur : rien d'autre
// n'est jamais affiché à cette place.
//
// Les mots sont ceux de l'ÉMETTEUR (titre du texte dans la langue de l'écran, sinon en anglais, sinon le premier ; à défaut son `event`,
// puis le phénomène d'origine), jamais réécrits. Une seule chose est changée : les retours à la ligne et les tabulations deviennent des
// espaces (la pastille tient sur une ligne ; la page, elle, garde les retours à la ligne de l'émetteur), et les espaces en tête, en
// queue ou en double sont retirés. Le texte est tenu d'un seul tenant dans `texte` : s'il ne tient pas dans la pastille, c'est l'interface
// qui le coupe avec « … » (ui_principal.cpp), pas ce fichier.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/i18n.hpp"
#include "ecran/vigie_alertes.hpp"
#include "ecran/vigie_textes.hpp"
#include "ecran/vigie_vue.hpp"

namespace ecran::vigie {

inline constexpr std::size_t BANDEAU_TEXTE_CAP = TITRE_CAP; // octets, zéro final compris

struct Bandeau {
    bool present = false;
    Niveau niveau = Niveau::Inconnu;          // couleur de la pastille (couleur_officielle du thème)
    Phenomene phenomene = Phenomene::Inconnu; // type d'alerte (icône du badge sur les frises et « Maintenant »)
    std::uint8_t autres = 0;                  // alertes en vigueur en plus de celle qui est montrée
    char texte[BANDEAU_TEXTE_CAP] = {};       // une ligne, UTF-8
    // Quand l'alerte commence et finit (instants UNIX UTC ; 0 : inconnu). Début : `debut` (onset), à défaut `effectif` ; fin : `fin` (ends), à
    // défaut `expire` (fin de validité du message). L'accueil en tire « 14–22 h » quand les deux tombent le même jour local.
    std::int64_t debut_s = 0;
    std::int64_t fin_s = 0;
    std::uint32_t empreinte = 0; // vigie::empreinte : change quand ce que la pastille ou la page montrent change
};

namespace detail {

// Copie `s` dans `sortie` : retours à la ligne et tabulations -> espace, espaces de bord et doubles retirés. Rend la longueur écrite.
constexpr std::size_t une_ligne(std::string_view s, char *sortie, std::size_t capacite) noexcept {
    if (sortie == nullptr || capacite == 0)
        return 0;
    std::size_t n = 0;
    bool espace_en_attente = false;
    for (const char c : s) {
        const bool blanc = c == ' ' || c == '\n' || c == '\r' || c == '\t';
        if (blanc) {
            espace_en_attente = n > 0;
            continue;
        }
        const std::size_t besoin = (espace_en_attente ? 1 : 0) + 1;
        if (n + besoin + 1 > capacite)
            break; // pas la place du caractère et du zéro : on s'arrête là (le texte a déjà la taille d'un titre, cela n'arrive pas)
        if (espace_en_attente)
            sortie[n++] = ' ';
        espace_en_attente = false;
        sortie[n++] = c;
    }
    sortie[n] = '\0';
    return n;
}

} // namespace detail

constexpr Bandeau composer_bandeau(const Alertes &a, const Vue &v, i18n::Langue langue) noexcept {
    Bandeau b;
    if (v.nombre == 0 || v.indices[0] >= a.nombre)
        return b;
    const Alerte &x = a.alertes[v.indices[0]];
    b.present = true;
    b.niveau = x.niveau;
    b.phenomene = x.phenomene;
    b.autres = static_cast<std::uint8_t>(v.nombre - 1);
    b.debut_s = x.debut ? *x.debut : (x.effectif ? *x.effectif : 0);
    b.fin_s = x.fin ? *x.fin : (x.expire ? *x.expire : 0);
    const std::string_view code_langue = i18n::code(langue);
    const Titre titre = titre_de(x, code_langue);
    std::size_t n = 0;
    if (titre.origine != OrigineTitre::Aucune)
        n = detail::une_ligne(titre.texte, b.texte, sizeof b.texte);
    if (n == 0)
        libelle_derive(x.phenomene, x.niveau, langue, b.texte,
                       sizeof b.texte); // les mots de Vigie, dans la langue de l'écran
    // L'empreinte de la page (tout ce qu'elle montre : le niveau et le texte de chaque alerte en vigueur, et donc leur nombre, d'où le niveau
    // et le « +N » de la pastille) puis ce que la pastille ajoute : son texte final (les mots de Vigie changent avec la langue de l'écran
    // même quand le texte de l'émetteur reste le même).
    std::uint32_t h = empreinte(a, v, code_langue);
    const auto octet = [&h](std::uint32_t o) { h = (h ^ (o & 0xFFu)) * 16777619u; };
    for (std::size_t i = 0; b.texte[i] != '\0' && i < sizeof b.texte; ++i)
        octet(static_cast<unsigned char>(b.texte[i]));
    octet(0);
    octet(static_cast<std::uint32_t>(b.phenomene));
    // la page ignore `effectif` (début de repli) : la pastille, elle, l'écrit
    for (const std::int64_t t : {b.debut_s, b.fin_s}) {
        for (int i = 0; i < 8; ++i)
            octet(static_cast<std::uint32_t>(static_cast<std::uint64_t>(t) >> (8 * i)));
    }
    b.empreinte = h;
    return b;
}

// ---- rubans de vigilances officielles dans les frises (ADR-0049) ---------------------------------------------------------------

struct RubanAlerte {
    Niveau niveau = Niveau::Inconnu;
    Phenomene phenomene = Phenomene::Inconnu;
    std::int64_t debut_s = 0; // 0 : inconnu (déjà commencée)
    std::int64_t fin_s = 0;   // fin exclue ; 0 : inconnue
};

struct AlertesFrises {
    std::uint8_t nombre = 0;
    RubanAlerte alertes[ALERTES_MAX] = {};
    std::uint32_t empreinte = 0;
};

namespace detail {

constexpr std::uint32_t empreinte_frises(const AlertesFrises &f) noexcept {
    std::uint32_t h = 2166136261u;
    const auto octet = [&h](std::uint32_t o) { h = (h ^ (o & 0xFFu)) * 16777619u; };
    const auto mot = [&octet](std::int64_t x) {
        for (int i = 0; i < 8; ++i)
            octet(static_cast<std::uint32_t>(static_cast<std::uint64_t>(x) >> (8 * i)));
    };
    octet(f.nombre);
    for (std::size_t i = 0; i < f.nombre && i < ALERTES_MAX; ++i) {
        octet(static_cast<std::uint32_t>(f.alertes[i].niveau));
        octet(static_cast<std::uint32_t>(f.alertes[i].phenomene));
        mot(f.alertes[i].debut_s);
        mot(f.alertes[i].fin_s);
    }
    return h;
}

} // namespace detail

// Toutes les alertes officielles non terminées à `maintenant_s` (y compris à venir), triées de la plus grave à la moins grave.
constexpr AlertesFrises composer_frises(const Alertes &a, std::int64_t maintenant_s, std::int64_t recu_s,
                                        NiveauMin minimum) noexcept {
    AlertesFrises f;
    if (a.statut != Statut::Ok || maintenant_s <= 0 || recu_s <= 0)
        return f;
    const std::int64_t age = maintenant_s - recu_s;
    for (std::size_t i = 0; i < a.nombre && i < ALERTES_MAX; ++i) {
        const Alerte &x = a.alertes[i];
        if (!niveau_suffisant(x.niveau, minimum) || !pas_finie(x, maintenant_s, age))
            continue;
        const std::optional<std::int64_t> fin_opt = fin_de(x);
        const std::int64_t fin_s = fin_opt ? fin_exclue_s(*fin_opt) : 0;
        const std::optional<std::int64_t> deb_opt = debut_de(x);
        const std::int64_t debut_s = deb_opt ? *deb_opt : 0;
        RubanAlerte r{x.niveau, x.phenomene, debut_s, fin_s};
        std::size_t place = f.nombre;
        while (place > 0) {
            const RubanAlerte &avant = f.alertes[place - 1];
            const bool passe_devant =
                r.niveau > avant.niveau || (r.niveau == avant.niveau && r.debut_s < avant.debut_s);
            if (!passe_devant)
                break;
            f.alertes[place] = f.alertes[place - 1];
            --place;
        }
        f.alertes[place] = r;
        ++f.nombre;
    }
    f.empreinte = detail::empreinte_frises(f);
    return f;
}

// Repli de compatibilité : quand l'appelant n'a rempli que `Bandeau`, construit un ruban unique.
constexpr AlertesFrises depuis_bandeau(const Bandeau &b) noexcept {
    AlertesFrises f;
    if (!b.present)
        return f;
    f.nombre = 1;
    f.alertes[0] = RubanAlerte{b.niveau, b.phenomene != Phenomene::Inconnu ? b.phenomene : Phenomene::Autre, b.debut_s,
                               b.fin_s > 0 ? fin_exclue_s(b.fin_s) : 0};
    f.empreinte = detail::empreinte_frises(f);
    return f;
}

// Jusqu'où dessiner une alerte dont la fin n'est pas communiquée. Une limite de dessin (27/12/2026), jamais une heure de fin : la page des
// alertes écrit toujours « Non communiquée ».
inline constexpr std::int64_t DESSIN_SANS_FIN_S = 30 * 3600;

// Borne le dessin des alertes de `f` sans fin communiquée : DESSIN_SANS_FIN_S à partir du plus tardif entre l'heure en cours et le début.
// Une alerte à venir ne disparaît donc pas avant de commencer, et la limite ne recule pas quand elle commence. L'heure en cours et non
// la minute : l'empreinte, donc le dessin des frises, ne change qu'une fois par heure. Une fin connue ne change pas, même plus lointaine.
constexpr void borner_sans_fin(AlertesFrises &f, std::int64_t maintenant_s) noexcept {
    if (maintenant_s <= 0)
        return;
    const std::int64_t heure_s = maintenant_s - maintenant_s % 3600;
    for (std::size_t i = 0; i < f.nombre && i < ALERTES_MAX; ++i) {
        RubanAlerte &r = f.alertes[i];
        if (r.fin_s == 0)
            r.fin_s = (r.debut_s > heure_s ? r.debut_s : heure_s) + DESSIN_SANS_FIN_S;
    }
    f.empreinte = detail::empreinte_frises(f);
}

// Une alerte se dessine-t-elle sur l'accueil ? Tout sauf le vert : un niveau que Vigie n'a pas reconnu a son ruban et son badge, dans la
// couleur neutre du thème (la page des alertes le montre aussi).
constexpr bool a_dessiner(Niveau n) noexcept { return n != Niveau::Vert; }

// Une alerte dessinée recouvre-t-elle [t0, t1) ? (`niveau_max_sur` rend `Inconnu` aussi bien pour « aucune » que pour un niveau inconnu.)
constexpr bool alerte_sur(const AlertesFrises &f, std::int64_t t0, std::int64_t t1) noexcept {
    if (t1 <= t0)
        return false;
    for (std::size_t i = 0; i < f.nombre && i < ALERTES_MAX; ++i) {
        const RubanAlerte &r = f.alertes[i];
        if (a_dessiner(r.niveau) && (r.debut_s == 0 || r.debut_s < t1) && (r.fin_s == 0 || r.fin_s > t0))
            return true;
    }
    return false;
}

// Niveau maximal des alertes de `f` dont la fenêtre recouvre [t0, t1).
constexpr Niveau niveau_max_sur(const AlertesFrises &f, std::int64_t t0, std::int64_t t1) noexcept {
    Niveau pire = Niveau::Inconnu;
    if (t1 <= t0)
        return pire;
    for (std::size_t i = 0; i < f.nombre && i < ALERTES_MAX; ++i) {
        const RubanAlerte &r = f.alertes[i];
        const bool apres_debut = r.debut_s == 0 || r.debut_s < t1;
        const bool avant_fin = r.fin_s == 0 || r.fin_s > t0;
        if (apres_debut && avant_fin && r.niveau > pire) {
            pire = r.niveau;
        }
    }
    return pire;
}

inline constexpr std::uint8_t PISTES_ALERTES_MAX = 3;

struct PistesAlertes {
    std::uint8_t nb_pistes = 0;
    std::uint8_t piste[ALERTES_MAX] = {};
    bool visible[ALERTES_MAX] = {};
};

// Affecte chaque alerte de `f` (déjà triée par gravité décroissante puis début croissant) visible sur [t0, t1) à la plus
// petite piste disponible parmi PISTES_ALERTES_MAX sans chevauchement strict. Au-delà de 3 alertes simultanées, la 4e et
// suivantes partagent la piste PISTES_ALERTES_MAX - 1.
constexpr PistesAlertes pistes_alertes(const AlertesFrises &f, std::int64_t t0, std::int64_t t1) noexcept {
    PistesAlertes out;
    if (t1 <= t0)
        return out;
    std::int64_t occ_d[PISTES_ALERTES_MAX][ALERTES_MAX] = {};
    std::int64_t occ_f[PISTES_ALERTES_MAX][ALERTES_MAX] = {};
    std::size_t occ_n[PISTES_ALERTES_MAX] = {};
    for (std::size_t i = 0; i < f.nombre && i < ALERTES_MAX; ++i) {
        const RubanAlerte &r = f.alertes[i];
        if (!a_dessiner(r.niveau))
            continue;
        const std::int64_t d = r.debut_s > 0 ? r.debut_s : t0;
        const std::int64_t fin = r.fin_s > 0 ? r.fin_s : t1;
        if (fin <= t0 || d >= t1)
            continue;
        const std::int64_t dc = d > t0 ? d : t0;
        const std::int64_t fc = fin < t1 ? fin : t1;
        if (fc <= dc)
            continue;
        std::uint8_t choisie = static_cast<std::uint8_t>(PISTES_ALERTES_MAX - 1);
        for (std::uint8_t k = 0; k < PISTES_ALERTES_MAX; ++k) {
            bool libre = true;
            for (std::size_t j = 0; j < occ_n[k]; ++j) {
                if (dc < occ_f[k][j] && fc > occ_d[k][j]) {
                    libre = false;
                    break;
                }
            }
            if (libre) {
                choisie = k;
                break;
            }
        }
        out.visible[i] = true;
        out.piste[i] = choisie;
        if (occ_n[choisie] < ALERTES_MAX) {
            occ_d[choisie][occ_n[choisie]] = dc;
            occ_f[choisie][occ_n[choisie]] = fc;
            ++occ_n[choisie];
        }
        if (choisie + 1 > out.nb_pistes) {
            out.nb_pistes = static_cast<std::uint8_t>(choisie + 1);
        }
    }
    return out;
}

// Collecte les indices des alertes de `f` (toutes sauf vertes) recouvrant [t0, t1), dédoublonnées par phénomène (la plus grave est
// conservée ; Inconnu et Autre partagent le même slot de dédoublonnage).
constexpr std::size_t alertes_actives_sur(const AlertesFrises &f, std::int64_t t0, std::int64_t t1,
                                          std::uint8_t *indices, std::size_t cap) noexcept {
    if (indices == nullptr || cap == 0 || t1 <= t0)
        return 0;
    std::size_t n = 0;
    bool vu[NOMBRE_PHENOMENES] = {};
    for (std::size_t i = 0; i < f.nombre && i < ALERTES_MAX && n < cap; ++i) {
        const RubanAlerte &r = f.alertes[i];
        if (!a_dessiner(r.niveau))
            continue;
        const bool apres_debut = r.debut_s == 0 || r.debut_s < t1;
        const bool avant_fin = r.fin_s == 0 || r.fin_s > t0;
        if (!apres_debut || !avant_fin)
            continue;
        const Phenomene p = r.phenomene == Phenomene::Inconnu ? Phenomene::Autre : r.phenomene;
        const std::size_t slot = static_cast<std::size_t>(p);
        if (slot < NOMBRE_PHENOMENES && vu[slot])
            continue;
        if (slot < NOMBRE_PHENOMENES)
            vu[slot] = true;
        indices[n++] = static_cast<std::uint8_t>(i);
    }
    return n;
}

} // namespace ecran::vigie
