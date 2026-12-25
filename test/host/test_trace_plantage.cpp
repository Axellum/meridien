// Tests du noyau pur : la trace d'un plantage (trace_plantage.hpp, ADR-0051). Ce qu'on garde de la pile, ce qui rend une trace
// bonne ou mauvaise, la ligne écrite. La capture pendant un vrai plantage (main/trace_plantage.cpp) n'est PAS couverte ici.
#include <cstdint>
#include <string_view>

#include "ecran/trace_plantage.hpp"
#include "mini.hpp"

namespace p = ecran::plantage;

namespace {

constexpr p::Plage CODE[] = {{0x48000020u, 0x481bb600u}, {0x4ff402f0u, 0x4ff56200u}};

constexpr p::Trace exemple() {
    p::Trace t = {};
    t.genre = static_cast<std::uint32_t>(p::Genre::Exception);
    t.coeur = 1;
    t.cause = 5;
    t.pc = 0x48012344u;
    t.ra = 0x4801abcdu;
    t.sp = 0x4ff80010u;
    t.acces = 0x10u;
    t.uptime_s = 86400;
    t.demarrage = 812;
    t.total = 3;
    t.elf = 0x0a1b2c3du;
    p::voir_mot(t, 0x48000100u, CODE);
    p::voir_mot(t, 0x4ff40300u, CODE);
    p::copier(t.tache, "taskLVGL");
    p::sceller(t);
    return t;
}

constexpr int seules_les_adresses_du_code_sont_gardees() {
    p::Trace t = {};
    p::voir_mot(t, 0x74657263u, CODE); // des lettres (« cret »), comme un bout de mot de passe
    p::voir_mot(t, 0x4ff80010u, CODE); // une adresse de données
    p::voir_mot(t, 0u, CODE);
    VERIFIER(t.nb_adresses == 0 && t.adresses[0] == 0);
    p::voir_mot(t, 0x48000020u, CODE); // première adresse de la plage : dedans
    p::voir_mot(t, 0x481bb600u, CODE); // fin de la plage : dehors
    p::voir_mot(t, 0x4ff561feu, CODE); // le code en RAM compte aussi
    p::voir_mot(t, 0x4ff402eeu, CODE);
    VERIFIER(t.nb_adresses == 2 && t.adresses[0] == 0x48000020u && t.adresses[1] == 0x4ff561feu);
    return 0;
}

constexpr int un_registre_hors_du_code_est_ecarte() {
    VERIFIER(p::code_ou_zero(0x48012344u, CODE) == 0x48012344u && p::code_ou_zero(0x4ff40300u, CODE) == 0x4ff40300u);
    VERIFIER(p::code_ou_zero(0x74657263u, CODE) == 0u); // des lettres : la pile a été écrasée par un texte
    return 0;
}

constexpr int une_adresse_repetee_ne_prend_qu_une_place() {
    p::Trace t = {};
    p::voir_mot(t, 0x48000100u, CODE);
    p::voir_mot(t, 0x48000100u, CODE);
    p::voir_mot(t, 0x48000200u, CODE);
    p::voir_mot(t, 0x48000100u, CODE); // revenue plus loin dans la pile : c'est un autre appel
    VERIFIER(t.nb_adresses == 3 && t.adresses[2] == 0x48000100u);
    return 0;
}

constexpr int la_liste_pleine_garde_les_plus_recentes() {
    p::Trace t = {};
    for (std::uint32_t i = 0; i < p::MAX_ADRESSES + 10; ++i) {
        p::voir_mot(t, 0x48000100u + 4 * i, CODE);
    }
    VERIFIER(t.nb_adresses == p::MAX_ADRESSES);
    VERIFIER(t.adresses[0] == 0x48000100u &&
             t.adresses[p::MAX_ADRESSES - 1] == 0x48000100u + 4 * (p::MAX_ADRESSES - 1));
    VERIFIER(t.tache[0] == '\0');
    return 0;
}

constexpr int texte_coupe_et_nettoye() {
    char court[6] = {'z', 'z', 'z', 'z', 'z', 'z'};
    p::copier(court, "abcdefgh");
    VERIFIER(std::string_view(court) == "abcde");
    p::copier(court, "a\n\x7f\x01");
    VERIFIER(std::string_view(court) == "a???" && court[5] == '\0');
    p::copier(court, nullptr);
    VERIFIER(court[0] == '\0' && court[4] == '\0');
    return 0;
}

constexpr int une_trace_scellee_est_valide() {
    const p::Trace t = exemple();
    VERIFIER(p::valide(t));
    VERIFIER(t.marque == 0x504C4E54u && t.format == 1);
    return 0;
}

constexpr int une_memoire_quelconque_n_est_pas_une_trace() {
    VERIFIER(!p::valide(p::Trace{})); // mémoire à zéro
    p::Trace t = exemple();
    t.marque = 0; // déjà rangée
    VERIFIER(!p::valide(t));
    t = exemple();
    t.marque ^= 1u;
    t.somme = p::somme(t);
    VERIFIER(!p::valide(t));
    t = exemple();
    t.format = p::FORMAT + 1; // écrite par une autre version, sa somme juste
    t.somme = p::somme(t);
    VERIFIER(!p::valide(t));
    return 0;
}

constexpr int chaque_champ_compte_dans_la_somme() {
    const p::Trace bonne = exemple();
    std::uint32_t p::Trace::*const champs[] = {&p::Trace::genre, &p::Trace::coeur,    &p::Trace::cause,
                                               &p::Trace::pc,    &p::Trace::ra,       &p::Trace::sp,
                                               &p::Trace::acces, &p::Trace::uptime_s, &p::Trace::demarrage,
                                               &p::Trace::total, &p::Trace::elf,      &p::Trace::nb_adresses};
    for (const auto champ : champs) {
        p::Trace t = bonne;
        t.*champ ^= 0x100u;
        VERIFIER(p::somme(t) != bonne.somme && !p::valide(t));
    }
    p::Trace t = bonne;
    t.adresses[p::MAX_ADRESSES - 1] ^= 1u;
    VERIFIER(!p::valide(t));
    t = bonne;
    t.tache[3] = 'X';
    VERIFIER(!p::valide(t));
    t = bonne;
    t.detail[90] = 'X';
    VERIFIER(!p::valide(t));
    return 0;
}

// Même avec une somme juste, une trace qui ferait lire hors des tableaux est refusée.
constexpr int une_trace_dangereuse_est_refusee() {
    p::Trace t = exemple();
    t.nb_adresses = p::MAX_ADRESSES + 1;
    t.somme = p::somme(t);
    VERIFIER(!p::valide(t));
    t = exemple();
    t.tache[15] = 'X';
    t.somme = p::somme(t);
    VERIFIER(!p::valide(t));
    t = exemple();
    t.detail[95] = 'X';
    t.somme = p::somme(t);
    VERIFIER(!p::valide(t));
    return 0;
}

constexpr int la_ligne_dit_tout() {
    p::Trace t = exemple();
    char ligne[p::LIGNE_MAX] = {};
    std::size_t n = p::ecrire_ligne(t, ligne, sizeof ligne);
    constexpr std::string_view attendu =
        "genre=exception total=3 demarrage=812 uptime_s=86400 tache=taskLVGL coeur=1 cause=0x00000005 acces=0x00000010 "
        "sp=0x4ff80010 elf=0a1b2c3d pc=0x48012344 ra=0x4801abcd pile=0x48000100 0x4ff40300";
    VERIFIER(std::string_view(ligne) == attendu && n == attendu.size());
    t.genre = static_cast<std::uint32_t>(p::Genre::Abandon);
    p::copier(t.detail, "assert failed: f x.c:12 (p)");
    n = p::ecrire_ligne(t, ligne, sizeof ligne);
    const std::string_view avec(ligne, n);
    VERIFIER(avec.substr(0, 11) == "genre=abort" && avec.substr(n - 34) == "detail=assert failed: f x.c:12 (p)");
    return 0;
}

constexpr int chaque_genre_a_son_nom() {
    const auto nom = [](p::Genre g) { return std::string_view(p::nom_du_genre(static_cast<std::uint32_t>(g))); };
    VERIFIER(nom(p::Genre::Exception) == "exception" && nom(p::Genre::Abandon) == "abort");
    VERIFIER(nom(p::Genre::ChienInterruptions) == "chien_interruptions");
    VERIFIER(nom(p::Genre::Autre) == "autre" && std::string_view(p::nom_du_genre(99)) == "autre");
    return 0;
}

constexpr int la_plus_longue_ligne_tient() {
    p::Trace t = {};
    t.genre = static_cast<std::uint32_t>(p::Genre::ChienInterruptions);
    t.coeur = t.total = t.demarrage = t.uptime_s = 0xffffffffu;
    t.nb_adresses = p::MAX_ADRESSES;
    p::copier(t.tache, "abcdefghijklmnopqrstuvwxyz");
    for (std::size_t i = 0; i + 1 < sizeof t.detail; ++i) {
        t.detail[i] = 'd';
    }
    char ligne[p::LIGNE_MAX] = {};
    const std::size_t n = p::ecrire_ligne(t, ligne, sizeof ligne);
    VERIFIER(n + 1 < p::LIGNE_MAX && ligne[n - 1] == 'd'); // pas coupée
    char court[20] = {};
    VERIFIER(p::ecrire_ligne(t, court, sizeof court) == 19 && std::string_view(court) == "genre=chien_interru");
    VERIFIER(p::ecrire_ligne(t, court, 0) == 0);
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(seules_les_adresses_du_code_sont_gardees)                                                                        \
    X(un_registre_hors_du_code_est_ecarte)                                                                             \
    X(une_adresse_repetee_ne_prend_qu_une_place)                                                                       \
    X(la_liste_pleine_garde_les_plus_recentes)                                                                         \
    X(texte_coupe_et_nettoye)                                                                                          \
    X(une_trace_scellee_est_valide)                                                                                    \
    X(une_memoire_quelconque_n_est_pas_une_trace)                                                                      \
    X(chaque_champ_compte_dans_la_somme)                                                                               \
    X(une_trace_dangereuse_est_refusee)                                                                                \
    X(la_ligne_dit_tout)                                                                                               \
    X(chaque_genre_a_son_nom)                                                                                          \
    X(la_plus_longue_ligne_tient)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
