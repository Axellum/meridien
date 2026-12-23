// Tests de l'ouverture de la mémoire des réglages (nvs_ouverture.hpp) : une erreur passagère n'efface rien.
//
// Chaque test est évalué à la compilation (static_assert) ET à l'exécution (voir mini.hpp).
#include <cstdint>
#include <initializer_list>

#include "ecran/nvs_ouverture.hpp"
#include "mini.hpp"

namespace no = ecran::nvs_ouverture;
using no::Etat;

namespace {

// Une puce simulée : `suite` donne la réponse de chaque init(), la dernière se répète. Effacer rend la mémoire lisible, sauf panne.
struct Puce {
    Etat suite[4] = {Etat::Ouverte, Etat::Ouverte, Etat::Ouverte, Etat::Ouverte};
    bool effacement_guerit = true;
    bool effacement_reussit = true;
    int inits = 0;
    int effacements = 0;
    int inits_avant_effacement = 0;
    std::uint32_t attendu_ms = 0;

    constexpr Etat init() {
        const int i = inits < 3 ? inits : 3;
        ++inits;
        return effacements > 0 && effacement_guerit && effacement_reussit ? Etat::Ouverte : suite[i];
    }
    constexpr void effacer() {
        if (effacements == 0) {
            inits_avant_effacement = inits;
        }
        ++effacements;
    }
    constexpr void attendre(std::uint32_t ms) { attendu_ms += ms; }
};

constexpr Puce toujours(Etat e) {
    Puce p;
    for (Etat &s : p.suite) {
        s = e;
    }
    return p;
}

constexpr int une_memoire_saine_ou_vierge_s_ouvre_du_premier_coup() {
    Puce p;
    const no::Resultat r = no::ouvrir(p);
    VERIFIER(r.lisible && !r.effacement_tente && r.essais == 1);
    VERIFIER(p.effacements == 0 && p.attendu_ms == 0);
    return 0;
}

constexpr int une_erreur_passagere_ne_fait_rien_perdre() {
    Puce p;
    p.suite[0] = Etat::ErreurAutre;
    p.suite[1] = Etat::ErreurAutre;
    const no::Resultat r = no::ouvrir(p);
    VERIFIER(r.lisible && !r.effacement_tente && r.essais == 3);
    VERIFIER(p.effacements == 0 && p.attendu_ms == 200);
    return 0;
}

constexpr int une_erreur_qui_dure_demarre_sans_reglages_et_n_efface_pas() {
    Puce p = toujours(Etat::ErreurAutre);
    const no::Resultat r = no::ouvrir(p);
    VERIFIER(!r.lisible && !r.effacement_tente);
    VERIFIER(p.effacements == 0 && p.inits == no::ESSAIS_MAX);
    return 0;
}

constexpr int les_deux_cas_prevus_reformatent_une_fois_confirmes() {
    for (const Etat e : {Etat::PagesPleines, Etat::AutreFormat}) {
        Puce p = toujours(e);
        const no::Resultat r = no::ouvrir(p);
        VERIFIER(r.lisible && r.effacement_tente);
        VERIFIER(p.effacements == 1 && p.inits_avant_effacement == 2);
    }
    return 0;
}

constexpr int un_cas_prevu_vu_une_seule_fois_n_efface_pas() {
    Puce p;
    p.suite[0] = Etat::PagesPleines;
    VERIFIER(no::ouvrir(p).lisible && p.effacements == 0);
    Puce q; // deux raisons différentes : rien n'est confirmé
    q.suite[0] = Etat::PagesPleines;
    q.suite[1] = Etat::AutreFormat;
    VERIFIER(no::ouvrir(q).lisible && q.effacements == 0);
    return 0;
}

constexpr int jamais_deux_effacements() {
    Puce p = toujours(Etat::PagesPleines);
    p.effacement_guerit = false;
    const no::Resultat r = no::ouvrir(p);
    VERIFIER(!r.lisible && r.effacement_tente);
    VERIFIER(p.effacements == 1 && p.inits == no::ESSAIS_MAX);
    return 0;
}

constexpr int un_effacement_rate_n_est_pas_retente_mais_il_est_dit() {
    Puce p = toujours(Etat::PagesPleines);
    p.effacement_reussit = false;
    const no::Resultat r = no::ouvrir(p);
    VERIFIER(!r.lisible && r.effacement_tente);
    VERIFIER(p.effacements == 1 && p.inits == no::ESSAIS_MAX);
    return 0;
}

constexpr int jamais_d_effacement_au_dernier_essai() {
    Puce p; // trois erreurs passagères, puis un cas prévu, confirmé seulement au cinquième et dernier essai
    p.suite[0] = Etat::ErreurAutre;
    p.suite[1] = Etat::ErreurAutre;
    p.suite[2] = Etat::ErreurAutre;
    p.suite[3] = Etat::PagesPleines;
    const no::Resultat r = no::ouvrir(p);
    VERIFIER(!r.lisible && !r.effacement_tente);
    VERIFIER(p.effacements == 0 && p.inits == no::ESSAIS_MAX);
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(une_memoire_saine_ou_vierge_s_ouvre_du_premier_coup)                                                             \
    X(une_erreur_passagere_ne_fait_rien_perdre)                                                                        \
    X(une_erreur_qui_dure_demarre_sans_reglages_et_n_efface_pas)                                                       \
    X(les_deux_cas_prevus_reformatent_une_fois_confirmes)                                                              \
    X(un_cas_prevu_vu_une_seule_fois_n_efface_pas)                                                                     \
    X(jamais_deux_effacements)                                                                                         \
    X(un_effacement_rate_n_est_pas_retente_mais_il_est_dit)                                                            \
    X(jamais_d_effacement_au_dernier_essai)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
