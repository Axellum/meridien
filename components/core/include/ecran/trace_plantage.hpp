// Noyau pur : la TRACE D'UN PLANTAGE, de quoi retrouver la ligne de code fautive sans câble série (ADR-0051).
//
// Pourquoi : quand l'écran plante, il redémarre tout seul et la description du plantage ne part que sur le port série. Personne
// n'y est branché en temps normal : la cause est perdue. Ici on retient l'essentiel dans une petite structure de taille fixe.
//
// Ce fichier décide de ce qu'on garde, dit si une trace relue est bonne et l'écrit en une ligne. La capture (gestionnaire de
// plantage, mémoire conservée au redémarrage) et la mémoire permanente sont dans main/trace_plantage.cpp, essayées seulement sur la
// carte.
//
// Règles :
//  - De la pile, on ne garde QUE les mots qui sont des adresses du code du firmware. `pc` et `ra` passent le même filtre : une pile
//    écrasée par un texte y mettrait des lettres de ce texte. Restent, tels quels : l'adresse d'un accès interdit, le haut de la
//    pile, le nom de la tâche et le message d'un abort ou d'un assert.
//  - Aucune allocation, aucun flottant, aucun appel : ces fonctions tournent pendant un plantage.
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace ecran::plantage {

inline constexpr std::uint32_t MARQUE = 0x504C4E54u; // « PLNT » : distingue une trace d'une mémoire quelconque
inline constexpr std::uint32_t FORMAT = 1; // à augmenter si la structure change : les anciennes traces sont ignorées
inline constexpr std::size_t MAX_ADRESSES = 24;
inline constexpr std::size_t MAX_MOTS_LUS = 512; // 2 Ko de pile au plus

enum class Genre : std::uint32_t { Exception, Abandon, ChienInterruptions, Autre };

struct Trace {
    std::uint32_t marque;
    std::uint32_t format;
    std::uint32_t genre; // Genre
    std::uint32_t coeur;
    std::uint32_t cause; // registre mcause
    std::uint32_t pc;    // l'instruction qui a planté
    std::uint32_t ra;    // l'adresse de retour
    std::uint32_t sp;    // le haut de la pile
    std::uint32_t acces; // registre mtval : l'adresse lue ou écrite, pour un accès interdit
    std::uint32_t uptime_s;
    std::uint32_t demarrage; // numéro du démarrage qui a planté ; 0 : inconnu
    std::uint32_t total;     // plantages depuis que la mémoire permanente existe
    std::uint32_t elf;       // début du SHA-256 de l'ELF qui tournait : le fichier à donner à addr2line
    std::uint32_t nb_adresses;
    std::uint32_t
        adresses[MAX_ADRESSES]; // adresses de code trouvées sur la pile, de la plus récente à la plus ancienne
    char tache[16];
    char detail[96]; // le texte d'un abort ou d'un assert, sinon vide
    std::uint32_t somme;
};

static_assert(sizeof(Trace) == 14 * 4 + MAX_ADRESSES * 4 + 16 + 96 + 4,
              "pas de trou : la somme de contrôle porte sur les champs");

// Un intervalle d'adresses [debut, fin[ où se trouve du code du firmware.
struct Plage {
    std::uint32_t debut;
    std::uint32_t fin;
};

template <std::size_t N> constexpr bool adresse_de_code(std::uint32_t a, const Plage (&plages)[N]) noexcept {
    for (const Plage &p : plages) {
        if (a >= p.debut && a < p.fin) {
            return true;
        }
    }
    return false;
}

// Un registre qui devrait contenir une adresse de code : 0 s'il contient autre chose (retour écrasé, saut dans le vide).
template <std::size_t N> constexpr std::uint32_t code_ou_zero(std::uint32_t a, const Plage (&plages)[N]) noexcept {
    return adresse_de_code(a, plages) ? a : 0u;
}

// Un mot lu sur la pile : gardé seulement si c'est une adresse de code, s'il reste de la place et s'il ne répète pas le précédent.
template <std::size_t N> constexpr void voir_mot(Trace &t, std::uint32_t mot, const Plage (&plages)[N]) noexcept {
    if (t.nb_adresses >= MAX_ADRESSES || !adresse_de_code(mot, plages)) {
        return;
    }
    if (t.nb_adresses > 0 && t.adresses[t.nb_adresses - 1] == mot) {
        return;
    }
    t.adresses[t.nb_adresses++] = mot;
}

// Copie un texte dans un champ : ASCII affichable seulement (le reste devient « ? »), coupé à la place disponible, zéros derrière.
template <std::size_t N> constexpr void copier(char (&vers)[N], const char *depuis) noexcept {
    std::size_t i = 0;
    if (depuis != nullptr) {
        for (; i + 1 < N && depuis[i] != '\0'; ++i) {
            const char c = depuis[i];
            vers[i] = (c >= ' ' && c <= '~') ? c : '?';
        }
    }
    for (; i < N; ++i) {
        vers[i] = '\0';
    }
}

// Somme de contrôle (FNV-1a sur 32 bits) de tous les champs, sauf elle-même.
constexpr std::uint32_t somme(const Trace &t) noexcept {
    std::uint32_t h = 2166136261u;
    const auto octet = [&h](std::uint8_t o) { h = (h ^ o) * 16777619u; };
    const auto mot = [&octet](std::uint32_t m) {
        for (int i = 0; i < 4; ++i) {
            octet(static_cast<std::uint8_t>(m >> (8 * i)));
        }
    };
    for (const std::uint32_t m : {t.marque, t.format, t.genre, t.coeur, t.cause, t.pc, t.ra, t.sp, t.acces, t.uptime_s,
                                  t.demarrage, t.total, t.elf, t.nb_adresses}) {
        mot(m);
    }
    for (const std::uint32_t m : t.adresses) {
        mot(m);
    }
    for (const char c : t.tache) {
        octet(static_cast<std::uint8_t>(c));
    }
    for (const char c : t.detail) {
        octet(static_cast<std::uint8_t>(c));
    }
    return h;
}

constexpr void sceller(Trace &t) noexcept {
    t.marque = MARQUE;
    t.format = FORMAT;
    t.somme = somme(t);
}

// Vrai si la mémoire relue est une trace entière écrite par ce format. À la mise sous tension la mémoire conservée contient
// n'importe quoi : la marque et la somme l'écartent. Les textes doivent finir par un zéro : ils sont affichés tels quels.
constexpr bool valide(const Trace &t) noexcept {
    return t.marque == MARQUE && t.format == FORMAT && t.nb_adresses <= MAX_ADRESSES &&
           t.tache[sizeof t.tache - 1] == '\0' && t.detail[sizeof t.detail - 1] == '\0' && t.somme == somme(t);
}

constexpr const char *nom_du_genre(std::uint32_t genre) noexcept {
    switch (static_cast<Genre>(genre)) {
    case Genre::Exception:
        return "exception";
    case Genre::Abandon:
        return "abort";
    case Genre::ChienInterruptions:
        return "chien_interruptions";
    default:
        return "autre";
    }
}

// Place qu'il faut à coup sûr pour la ligne de ecrire_ligne().
inline constexpr std::size_t LIGNE_MAX = 640;

// La trace en une ligne (journal série et GET /api/system) ; les adresses de « pile » se donnent telles quelles à addr2line.
// Rend la longueur écrite ; toujours un zéro final si `capacite` > 0, et la ligne est coupée si la place manque.
constexpr std::size_t ecrire_ligne(const Trace &t, char *sortie, std::size_t capacite) noexcept {
    std::size_t n = 0;
    const auto car = [&](char c) {
        if (n + 1 < capacite) {
            sortie[n++] = c;
        }
    };
    const auto texte = [&](const char *s) {
        for (; *s != '\0'; ++s) {
            car(*s);
        }
    };
    const auto decimal = [&](std::uint32_t v) {
        char chiffres[10] = {};
        int k = 0;
        do {
            chiffres[k++] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v != 0);
        while (k > 0) {
            car(chiffres[--k]);
        }
    };
    const auto hexa = [&](std::uint32_t v) {
        for (int i = 28; i >= 0; i -= 4) {
            car("0123456789abcdef"[(v >> i) & 15u]);
        }
    };
    texte("genre=");
    texte(nom_du_genre(t.genre));
    texte(" total=");
    decimal(t.total);
    texte(" demarrage=");
    decimal(t.demarrage);
    texte(" uptime_s=");
    decimal(t.uptime_s);
    texte(" tache=");
    texte(t.tache);
    texte(" coeur=");
    decimal(t.coeur);
    texte(" cause=0x");
    hexa(t.cause);
    texte(" acces=0x");
    hexa(t.acces);
    texte(" sp=0x");
    hexa(t.sp);
    texte(" elf=");
    hexa(t.elf);
    texte(" pc=0x");
    hexa(t.pc);
    texte(" ra=0x");
    hexa(t.ra);
    texte(" pile=");
    for (std::uint32_t i = 0; i < t.nb_adresses && i < MAX_ADRESSES; ++i) {
        if (i > 0) {
            car(' ');
        }
        texte("0x");
        hexa(t.adresses[i]);
    }
    if (t.detail[0] != '\0') {
        texte(" detail=");
        texte(t.detail);
    }
    if (capacite > 0) {
        sortie[n] = '\0';
    }
    return n;
}

} // namespace ecran::plantage
