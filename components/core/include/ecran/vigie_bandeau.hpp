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
    if (age < 0 || age > AGE_MAX_S)
        return f;
    for (std::size_t i = 0; i < a.nombre && i < ALERTES_MAX; ++i) {
        const Alerte &x = a.alertes[i];
        if (!niveau_suffisant(x.niveau, minimum) || x.etat == Etat::Annule || x.niveau == Niveau::Vert)
            continue;
        const std::optional<std::int64_t> fin_opt = x.fin ? x.fin : x.expire;
        const std::int64_t fin_s = fin_opt ? fin_exclue_s(*fin_opt) : 0;
        if (fin_s != 0 && fin_s <= maintenant_s)
            continue; // déjà terminée
        const std::optional<std::int64_t> deb_opt = x.debut ? x.debut : x.effectif;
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

} // namespace ecran::vigie
