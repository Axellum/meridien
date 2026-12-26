// Noyau pur : quelles alertes montrer MAINTENANT, dans quel ordre, avec quels mots. C++17 standard, aucun include ESP-IDF ni LVGL, aucune
// allocation, évaluable à la compilation. S'appuie sur vigie_alertes.hpp (la lecture de la réponse de Vigie).
//
// « En vigueur » (ADR-0009) : une alerte est montrée seulement si, à `maintenant_s`,
//   - elle n'est pas annulée (`Etat::Annule`) et son niveau n'est pas « vert » ;
//   - son début est passé : `debut` (onset), à défaut `effectif` ; un début inconnu compte comme « déjà commencée » (l'émetteur la
//     publie dans son flux) ; une alerte qui commence DANS LE FUTUR est « à venir » : la page la montre à part (`composer_a_venir`) ;
//   - sa fin n'est pas passée : `fin` (ends), à défaut `expire` (expires), la fin étant EXCLUE sauf à « hh:59:59 » (voir
//     `fin_exclue_s`). Une alerte dont la fin est connue tient jusqu'à cette fin, même sans nouvelle de Vigie : une tempête qui coupe
//     la box ne doit pas l'effacer ; la page dit alors quand elle a été reçue ;
//   - sans fin connue, la réponse qui la porte a moins de AGE_MAX_S (6 h) : au-delà on ne sait plus si elle tient encore.
// Le niveau doit atteindre le niveau minimal du réglage ; un niveau INCONNU (absent ou hors de la table de Vigie) n'est montré que
// pour le réglage « Jaune » (le plus bas), en couleur neutre : on ne le classe pas à la place de l'émetteur.
//
// Les mots : l'écran montre en priorité ceux de l'ÉMETTEUR (`titre_de` : titre du texte dans la langue de l'écran, sinon en anglais,
// sinon le premier ; à défaut `event`, puis le phénomène d'origine) ; en dernier recours les mots de Vigie, dérivés (vigie_textes.hpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/vigie_alertes.hpp"

namespace ecran::vigie {

// Réglage « niveau minimal » : les valeurs sont celles enregistrées en NVS (ne jamais les renuméroter).
enum class NiveauMin : std::uint8_t { Jaune = 0, Orange = 1, Rouge = 2 };
inline constexpr std::size_t NOMBRE_NIVEAUX_MIN = 3;

constexpr NiveauMin niveau_min_depuis_indice(int i, NiveauMin defaut = NiveauMin::Jaune) noexcept {
    return (i >= 0 && i < static_cast<int>(NOMBRE_NIVEAUX_MIN)) ? static_cast<NiveauMin>(i) : defaut;
}

inline constexpr std::int64_t AGE_MAX_S = 6 * 3600;

// Le niveau atteint-il le minimum demandé ? « Vert » jamais. Inconnu : seulement pour « Jaune ».
constexpr bool niveau_suffisant(Niveau n, NiveauMin minimum) noexcept {
    switch (minimum) {
    case NiveauMin::Jaune:
        return n == Niveau::Inconnu || n >= Niveau::Jaune;
    case NiveauMin::Orange:
        return n >= Niveau::Orange;
    case NiveauMin::Rouge:
        return n >= Niveau::Rouge;
    }
    return false;
}

// L'instant (secondes UTC) à partir duquel une alerte de fin `fin` n'est plus en vigueur : la fin elle-même, sauf quand l'émetteur
// l'écrit à « hh:59:59 », la dernière seconde d'une heure pleine (l'AEMET), alors que le suivant commence à « hh:00:00 » (le DWD) :
// cette seconde-là est encore dans l'alerte. Sans cela deux avertissements qui se suivent ainsi laissent l'écran muet UNE seconde (la
// pastille disparaît puis revient). Toute autre fin reste exclue : on ne prolonge pas une alerte au-delà de ce que l'émetteur a écrit.
constexpr std::int64_t fin_exclue_s(std::int64_t fin) noexcept { return (fin + 1) % 3600 == 0 ? fin + 1 : fin; }

// Début et fin d'une alerte, avec leurs replis (voir l'en-tête) ; vides : inconnus.
constexpr std::optional<std::int64_t> debut_de(const Alerte &a) noexcept { return a.debut ? a.debut : a.effectif; }
constexpr std::optional<std::int64_t> fin_de(const Alerte &a) noexcept { return a.fin ? a.fin : a.expire; }

// L'alerte tient-elle encore à `maintenant_s` (secondes UTC), qu'elle ait commencé ou non, la réponse qui la porte ayant `age_s` secondes ?
constexpr bool pas_finie(const Alerte &a, std::int64_t maintenant_s, std::int64_t age_s) noexcept {
    if (age_s < 0)
        return false;
    if (a.etat == Etat::Annule || a.niveau == Niveau::Vert)
        return false;
    const std::optional<std::int64_t> fin = fin_de(a);
    return fin ? maintenant_s < fin_exclue_s(*fin) : age_s <= AGE_MAX_S;
}

constexpr bool commencee(const Alerte &a, std::int64_t maintenant_s) noexcept {
    const std::optional<std::int64_t> debut = debut_de(a);
    return !debut || maintenant_s >= *debut;
}

// En vigueur : commencée et pas finie. À venir : pas encore commencée, et pas finie.
constexpr bool en_vigueur(const Alerte &a, std::int64_t maintenant_s, std::int64_t age_s) noexcept {
    return pas_finie(a, maintenant_s, age_s) && commencee(a, maintenant_s);
}
constexpr bool a_venir(const Alerte &a, std::int64_t maintenant_s, std::int64_t age_s) noexcept {
    return pas_finie(a, maintenant_s, age_s) && !commencee(a, maintenant_s);
}

struct Vue {
    std::uint8_t nombre = 0; // alertes à montrer
    std::uint8_t indices[ALERTES_MAX] =
        {};                        // leurs rangs dans Alertes::alertes : la plus grave d'abord, puis la plus ancienne
    Niveau pire = Niveau::Inconnu; // niveau de la première (Inconnu si `nombre` vaut 0)
    constexpr bool vide() const noexcept { return nombre == 0; }
};

namespace detail {

// Les alertes de `a` retenues par `garder` (en_vigueur ou a_venir), triées. Voir `composer`.
constexpr Vue composer_si(const Alertes &a, std::int64_t maintenant_s, std::int64_t recu_s, NiveauMin minimum,
                          bool (*garder)(const Alerte &, std::int64_t, std::int64_t) noexcept) noexcept {
    Vue v;
    if (a.statut != Statut::Ok || maintenant_s <= 0 || recu_s <= 0)
        return v;
    const std::int64_t age = maintenant_s - recu_s;
    for (std::size_t i = 0; i < a.nombre && i < ALERTES_MAX; ++i) {
        const Alerte &x = a.alertes[i];
        if (!niveau_suffisant(x.niveau, minimum) || !garder(x, maintenant_s, age))
            continue;
        // Insertion stable : plus grave d'abord, puis début le plus ancien (inconnu = le plus ancien), puis l'ordre de la réponse.
        std::size_t place = v.nombre;
        while (place > 0) {
            const Alerte &avant = a.alertes[v.indices[place - 1]];
            const bool passe_devant =
                x.niveau > avant.niveau || (x.niveau == avant.niveau && x.debut.value_or(0) < avant.debut.value_or(0));
            if (!passe_devant)
                break;
            v.indices[place] = v.indices[place - 1];
            --place;
        }
        v.indices[place] = static_cast<std::uint8_t>(i);
        ++v.nombre;
    }
    if (v.nombre > 0)
        v.pire = a.alertes[v.indices[0]].niveau;
    return v;
}

} // namespace detail

// Les alertes de `a` à montrer à `maintenant_s` (secondes UTC ; 0 ou moins : l'heure n'est pas connue, rien n'est montré), la réponse
// ayant été reçue à `recu_s` (même horloge). `a.statut` autre que Ok : rien.
constexpr Vue composer(const Alertes &a, std::int64_t maintenant_s, std::int64_t recu_s, NiveauMin minimum) noexcept {
    return detail::composer_si(a, maintenant_s, recu_s, minimum, en_vigueur);
}

// Celles qui n'ont pas encore commencé, même tri : avec `composer`, exactement les alertes des frises (vigie_bandeau.hpp).
constexpr Vue composer_a_venir(const Alertes &a, std::int64_t maintenant_s, std::int64_t recu_s,
                               NiveauMin minimum) noexcept {
    return detail::composer_si(a, maintenant_s, recu_s, minimum, a_venir);
}

// Ce que vaut la réponse en mémoire : une liste vide ne veut dire « aucune alerte » que si elle est `Lue`.
enum class Lecture : std::uint8_t {
    NonLue = 0, // rien à croire : pas de réponse, réponse de plus de 6 h, ou aucune source officielle lue pour ce lieu
    Incomplete, // une partie seulement : une source muette ou ancienne, des avertissements impossibles à rattacher au lieu, plus
                // d'alertes que la mémoire n'en garde (`omises`)
    Lue,
};

// `a` nul : aucune réponse en mémoire.
constexpr Lecture lecture_de(const Alertes *a, std::int64_t maintenant_s, std::int64_t recu_s) noexcept {
    if (a == nullptr || a->statut != Statut::Ok || maintenant_s <= 0 || recu_s <= 0 || maintenant_s < recu_s)
        return Lecture::NonLue;
    if (maintenant_s - recu_s > AGE_MAX_S || a->couverture.sources_lues == 0)
        return Lecture::NonLue;
    return a->couverture.complete() && a->omises == 0 ? Lecture::Lue : Lecture::Incomplete;
}

// Le temps que la première réponse arrive (premier essai 60 à 120 s après le réseau, puis à chaque changement de ville, de langue ou
// d'adresse, qui oublie la réponse) : l'accueil ne dit rien encore.
inline constexpr std::int64_t ATTENTE_PREMIERE_REPONSE_S = 5 * 60;

// Depuis combien de secondes on attend une réponse. `horloge_s` : secondes depuis le démarrage de l'appareil (jamais l'heure du monde).
struct AttenteReponse {
    std::int64_t depuis_s = 0; // 0 : le démarrage

    // `rien_a_attendre` : une réponse est en mémoire, ou les alertes sont désactivées.
    constexpr std::int64_t avancer(bool rien_a_attendre, std::int64_t horloge_s) noexcept {
        if (rien_a_attendre)
            depuis_s = horloge_s;
        return horloge_s - depuis_s;
    }
};

// L'accueil dit-il « Vigilances non lues » à côté de la ville ? Seulement quand rien n'a été lu ; une liste incomplète se dit sur la
// page. `attente_s` : voir AttenteReponse.
constexpr bool accueil_dit_non_lues(const Alertes *a, std::int64_t maintenant_s, std::int64_t recu_s,
                                    std::int64_t attente_s) noexcept {
    if (a == nullptr && attente_s < ATTENTE_PREMIERE_REPONSE_S)
        return false;
    return lecture_de(a, maintenant_s, recu_s) == Lecture::NonLue;
}

// Tout ce que la page des alertes montre à un instant donné.
struct VuePage {
    Lecture lecture = Lecture::NonLue;
    bool ancienne = false;       // la réponse a plus de 6 h : chaque alerte gardée dit quand elle a été reçue
    bool sous_le_niveau = false; // des alertes tiennent, mais le niveau minimal du réglage les écarte
    Vue en_vigueur;
    Vue a_venir;
    // Clés de la table commune (i18n/*.yaml) ; vides : rien à dire.
    std::string_view phrase; // en tête de page
    std::string_view raison; // sous la phrase : pourquoi, ou ce qu'elle ne dit pas
};

inline constexpr std::string_view SOUS_LE_NIVEAU = "Des alertes hors du niveau choisi ne sont pas montrées.";

constexpr VuePage composer_page(const Alertes *a, std::int64_t maintenant_s, std::int64_t recu_s,
                                NiveauMin minimum) noexcept {
    VuePage p;
    p.lecture = lecture_de(a, maintenant_s, recu_s);
    if (a != nullptr) {
        p.en_vigueur = composer(*a, maintenant_s, recu_s, minimum);
        p.a_venir = composer_a_venir(*a, maintenant_s, recu_s, minimum);
        for (std::size_t i = 0; i < a->nombre && a->statut == Statut::Ok; ++i) {
            const Alerte &x = a->alertes[i];
            if (!niveau_suffisant(x.niveau, minimum) && pas_finie(x, maintenant_s, maintenant_s - recu_s))
                p.sous_le_niveau = true;
        }
        p.ancienne = a->statut == Statut::Ok && recu_s > 0 && maintenant_s - recu_s > AGE_MAX_S;
    }
    switch (p.lecture) {
    case Lecture::NonLue:
        p.phrase = "Vigilances non disponibles";
        if (p.ancienne)
            p.raison = "Pas de nouvelles de Vigie depuis plus de 6 heures.";
        else if (a != nullptr && a->statut == Statut::Ok && (maintenant_s <= 0 || maintenant_s < recu_s))
            break; // l'horloge n'est pas à l'heure : rien à expliquer, la réponse est là
        else if (a == nullptr || a->statut != Statut::Ok || recu_s <= 0)
            p.raison = "Pas encore de réponse de Vigie.";
        else if (a->couverture.source_absente)
            p.raison = "Les sources officielles n'ont pas répondu.";
        else
            p.raison = "Vigie ne lit aucune source officielle pour ce lieu.";
        break;
    case Lecture::Incomplete:
        if (!p.en_vigueur.vide())
            break; // l'alerte parle ; la carte des sources dit ce qui manque
        p.phrase = "Liste des alertes incomplète";
        if (p.sous_le_niveau)
            p.raison = SOUS_LE_NIVEAU;
        else if (a->omises == 0)
            p.raison = "Aucune n'est en vigueur parmi celles reçues.";
        break;
    case Lecture::Lue:
        if (!p.en_vigueur.vide())
            break;
        p.phrase = p.sous_le_niveau ? "Aucune alerte en vigueur au niveau choisi" : "Aucune alerte en vigueur";
        if (p.sous_le_niveau)
            p.raison = SOUS_LE_NIVEAU;
        break;
    }
    return p;
}

// La page ouverte montre-t-elle encore la même chose ? Faux : elle est à refaire. Une nouvelle réponse se reconnaît à son heure
// d'arrivée (`recu_s`), écrite sur la page ; le reste change avec l'heure ou le réglage du niveau.
constexpr bool meme_page(const VuePage &a, std::int64_t recu_a_s, const VuePage &b, std::int64_t recu_b_s) noexcept {
    const auto meme_vue = [](const Vue &x, const Vue &y) {
        if (x.nombre != y.nombre)
            return false;
        for (std::size_t i = 0; i < x.nombre && i < ALERTES_MAX; ++i) {
            if (x.indices[i] != y.indices[i])
                return false;
        }
        return true;
    };
    return recu_a_s == recu_b_s && a.lecture == b.lecture && a.ancienne == b.ancienne && a.phrase == b.phrase &&
           a.raison == b.raison && meme_vue(a.en_vigueur, b.en_vigueur) && meme_vue(a.a_venir, b.a_venir);
}

// Le texte de l'émetteur à montrer pour `langue` (« fr ») : celui de la langue de l'écran, sinon l'anglais, sinon le premier ;
// nullptr si l'alerte n'a aucun texte dessinable.
constexpr const Texte *choisir_texte(const Alerte &a, std::string_view langue) noexcept {
    if (a.nb_textes == 0)
        return nullptr;
    for (std::size_t i = 0; i < a.nb_textes && i < TEXTES_MAX; ++i) {
        if (langue_correspond(texte_de(a.textes[i].langue), langue))
            return &a.textes[i];
    }
    for (std::size_t i = 0; i < a.nb_textes && i < TEXTES_MAX; ++i) {
        if (langue_correspond(texte_de(a.textes[i].langue), "en"))
            return &a.textes[i];
    }
    return &a.textes[0];
}

enum class OrigineTitre : std::uint8_t {
    Aucune = 0,        // l'émetteur n'a rien dit de dessinable : l'écran compose avec les mots de Vigie
    TitreEmetteur,     // le titre du texte de l'émetteur
    Evenement,         // `event` de l'émetteur
    PhenomeneOriginal, // le phénomène comme l'émetteur l'écrit
};

struct Titre {
    std::string_view texte;
    OrigineTitre origine = OrigineTitre::Aucune;
};

// Le titre d'une alerte, en mots de l'émetteur quand il y en a.
constexpr Titre titre_de(const Alerte &a, std::string_view langue) noexcept {
    const Texte *t = choisir_texte(a, langue);
    if (t != nullptr && t->titre[0] != '\0')
        return {texte_de(t->titre), OrigineTitre::TitreEmetteur};
    if (a.evenement[0] != '\0')
        return {texte_de(a.evenement), OrigineTitre::Evenement};
    if (a.phenomene_original[0] != '\0')
        return {texte_de(a.phenomene_original), OrigineTitre::PhenomeneOriginal};
    return {};
}

// Empreinte (FNV-1a 32 bits) de ce que la bande et la page montrent : change quand une alerte apparaît, finit, change de niveau, de
// texte ou de langue. Sert à ne redessiner que si quelque chose a changé.
constexpr std::uint32_t empreinte(const Alertes &a, const Vue &v, std::string_view langue) noexcept {
    std::uint32_t h = 2166136261u;
    const auto octet = [&h](std::uint32_t o) { h = (h ^ (o & 0xFFu)) * 16777619u; };
    const auto mot = [&octet](std::int64_t x) {
        for (int i = 0; i < 8; ++i)
            octet(static_cast<std::uint32_t>(static_cast<std::uint64_t>(x) >> (8 * i)));
    };
    const auto chaine = [&octet](std::string_view s) {
        for (const char c : s)
            octet(static_cast<unsigned char>(c));
        octet(0);
    };
    octet(v.nombre);
    for (std::size_t i = 0; i < v.nombre; ++i) {
        const Alerte &x = a.alertes[v.indices[i]];
        octet(static_cast<std::uint32_t>(x.niveau));
        octet(static_cast<std::uint32_t>(x.phenomene));
        mot(x.debut.value_or(-1));
        mot(x.fin.value_or(-1));
        mot(x.expire.value_or(-1));
        chaine(titre_de(x, langue).texte);
        const Texte *t = choisir_texte(x, langue);
        if (t != nullptr) {
            chaine(texte_de(t->description));
            chaine(texte_de(t->consigne));
        }
        chaine(texte_de(x.zone));
        chaine(texte_de(x.emetteur));
        chaine(texte_de(x.attribution));
    }
    chaine(texte_de(a.attribution));
    chaine(texte_de(a.avertissement));
    return h;
}

} // namespace ecran::vigie
