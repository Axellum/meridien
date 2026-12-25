// Tests de age_meteo.hpp (ADR-0052) : la phrase qui dit de quand date une météo périmée, la même sur tous les écrans, dans les sept
// langues ; et l'essai dû que l'absence de réseau empêche (meteo_synthese.hpp, AttenteReseau).
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/age_meteo.hpp"
#include "ecran/meteo_synthese.hpp"
#include "mini.hpp"

using namespace ecran::age_meteo;
using ecran::i18n::Langue;
using sv = std::string_view;

namespace {

constexpr ecran::heure::Fuseau CET = ecran::heure::fuseau_fixe(3600);
constexpr std::int64_t MINUIT = 1'796'770'800; // 9 décembre 2026, minuit à Paris (UTC+1)
constexpr std::int64_t RELEVE = MINUIT + 7 * 3600 + 52 * 60;

constexpr bool dit(std::int64_t donnees_s, std::int64_t maintenant_s, Langue l, sv attendu) {
    char t[CAP_PHRASE] = {};
    const std::size_t n = phrase_perimee(t, sizeof t, donnees_s, maintenant_s, CET, l);
    return n == attendu.size() && sv(t, n) == attendu;
}

constexpr int moins_d_un_jour_l_heure() {
    VERIFIER(dit(RELEVE, RELEVE + 3 * 3600, Langue::Fr, "Données de 7 h 52 · périmées"));
    VERIFIER(dit(RELEVE, RELEVE + 3 * 3600, Langue::En, "Data from 07:52 · outdated"));
    VERIFIER(dit(RELEVE, RELEVE, Langue::Fr, "Données de 7 h 52 · périmées"));
    VERIFIER(dit(RELEVE, RELEVE + 86399, Langue::Fr, "Données de 7 h 52 · périmées"));
    return 0;
}

constexpr int a_partir_d_un_jour_la_date() {
    // La même heure le lendemain se lirait comme celle d'aujourd'hui.
    VERIFIER(dit(RELEVE, RELEVE + 86400, Langue::Fr, "Données du 9 décembre · périmées"));
    VERIFIER(dit(RELEVE, RELEVE + 86400, Langue::En, "Data from 9 December · outdated"));
    VERIFIER(dit(RELEVE, RELEVE + 86400, Langue::De, "Daten vom 9. Dezember · veraltet"));
    VERIFIER(dit(RELEVE, RELEVE + 86400, Langue::Nl, "Data van 9 december · verouderd"));
    VERIFIER(dit(RELEVE, RELEVE + 86400, Langue::Es, "Datos del 9 de diciembre · antiguos"));
    VERIFIER(dit(RELEVE, RELEVE + 86400, Langue::It, "Dati del 9 dicembre · vecchi"));
    VERIFIER(dit(RELEVE, RELEVE + 86400, Langue::Tr, "9 Aralık verileri · eski"));
    VERIFIER(dit(RELEVE - 8 * 86400, RELEVE, Langue::Fr, "Données du 1er décembre · périmées"));
    // La date est celle du lieu : 23 h 30 UTC le 8 est déjà le 9 à Paris.
    VERIFIER(dit(MINUIT + 1800, MINUIT + 3 * 86400, Langue::Fr, "Données du 9 décembre · périmées"));
    // L'heure de l'appareil n'est pas sûre, ou elle a reculé : la date aussi.
    VERIFIER(dit(RELEVE, 0, Langue::Fr, "Données du 9 décembre · périmées"));
    VERIFIER(dit(RELEVE, RELEVE - 1, Langue::Fr, "Données du 9 décembre · périmées"));
    return 0;
}

constexpr int sans_instant_la_phrase_courte() {
    VERIFIER(dit(0, RELEVE, Langue::Fr, "Données périmées"));
    VERIFIER(!dit(0, RELEVE, Langue::En, "Données périmées"));
    char t[12] = {'x'};
    VERIFIER(phrase_perimee(t, sizeof t, RELEVE, RELEVE + 60, CET, Langue::Fr) == 0 && t[0] == '\0');
    return 0;
}

constexpr int la_plus_longue_tient_dans_sa_place() {
    for (int l = 0; l < static_cast<int>(ecran::i18n::NOMBRE_LANGUES); ++l) {
        for (int mois = 0; mois < 12; ++mois) {
            char t[CAP_PHRASE] = {};
            const std::int64_t jour = MINUIT + (19 + mois * 30) * 86400LL;
            const std::size_t n = phrase_perimee(t, sizeof t, jour, jour + 2 * 86400, CET, static_cast<Langue>(l));
            VERIFIER(n > 0 && n < 60);
        }
    }
    return 0;
}

constexpr int sans_reseau_l_essai_du_vaut_trois_echecs() {
    using ecran::meteo::AttenteReseau;
    using ecran::meteo::ECHECS_POUR_PERIME;
    AttenteReseau a;
    VERIFIER(a.echecs(0) == 0);
    a.sans_reseau(1000, true);
    a.sans_reseau(1059, true); // un Wi-Fi qui se raccroche en moins d'une minute ne périme rien
    VERIFIER(a.echecs(0) == 0);
    a.reseau_revenu();
    a.sans_reseau(1070, true); // une autre coupure repart de zéro
    VERIFIER(a.echecs(0) == 0);
    a.sans_reseau(1130, true);
    VERIFIER(a.echecs(0) == ECHECS_POUR_PERIME);
    VERIFIER(a.echecs(7) == 7); // les vrais échecs, plus nombreux, passent devant
    a.reseau_revenu();
    VERIFIER(a.echecs(1) == ECHECS_POUR_PERIME); // le réseau est là, mais aucune réponse encore
    a.meteo_recue();
    VERIFIER(a.echecs(0) == 0);
    return 0;
}

// Le NWS et MET Norway ne se demandent qu'une ou deux fois par heure : la coupure compte entre deux essais, tant qu'elle dure.
constexpr int une_coupure_entre_deux_essais_ne_compte_que_tant_qu_elle_dure() {
    using ecran::meteo::AttenteReseau;
    using ecran::meteo::ECHECS_POUR_PERIME;
    AttenteReseau a;
    a.sans_reseau(0, false);
    a.sans_reseau(60, false);
    VERIFIER(a.echecs(0) == ECHECS_POUR_PERIME);
    a.reseau_revenu();
    VERIFIER(a.echecs(0) == 0);
    a.sans_reseau(100, false);
    a.sans_reseau(160, false);
    a.sans_reseau(162, true); // l'essai devient dû pendant la coupure : retenu
    a.reseau_revenu();
    VERIFIER(a.echecs(0) == ECHECS_POUR_PERIME);
    return 0;
}

constexpr int une_coupure_perime_la_meteo_a_trente_minutes() {
    ecran::meteo::Releve r;
    r.recu_a_s = RELEVE;
    ecran::meteo::AttenteReseau a;
    a.sans_reseau(0, true);
    a.sans_reseau(600, true);
    VERIFIER(!ecran::meteo::est_perime(r, RELEVE + 1800, a.echecs(0)));
    VERIFIER(ecran::meteo::est_perime(r, RELEVE + 1801, a.echecs(0)));
    return 0;
}

constexpr int une_vieille_reponse_est_datee_par_la_precedente() {
    using ecran::meteo::dater_par_la_precedente;
    using ecran::meteo::est_perime;
    ecran::meteo::Releve r;
    r.recu_a_s = RELEVE;
    dater_par_la_precedente(r, RELEVE - 60); // à jour : datée de sa réception
    VERIFIER(r.donnees_s == 0);
    r.ancienne = true;
    dater_par_la_precedente(r, 0); // aucune réponse à jour avant elle
    VERIFIER(r.donnees_s == 0 && est_perime(r, RELEVE, 0));
    dater_par_la_precedente(r, RELEVE + 1); // l'horloge a reculé entre les deux
    VERIFIER(r.donnees_s == 0);
    dater_par_la_precedente(r, RELEVE - 1140); // 19 minutes : ce n'est pas une vieille météo
    VERIFIER(r.donnees_s == RELEVE - 1140 && !est_perime(r, RELEVE, 0));
    VERIFIER(!est_perime(r, RELEVE + 660, 0) && est_perime(r, RELEVE + 661, 0));
    dater_par_la_precedente(r, RELEVE - 7200); // la réponse elle-même en disait plus
    VERIFIER(r.donnees_s == RELEVE - 1140);
    return 0;
}

constexpr int la_source_qui_se_dit_vieille_est_crue() {
    ecran::meteo::Releve r;
    r.recu_a_s = RELEVE;
    VERIFIER(!ecran::meteo::est_perime(r, RELEVE + 5, 0) && ecran::meteo::instant_des_donnees(r) == RELEVE);
    r.ancienne = true;
    VERIFIER(ecran::meteo::est_perime(r, RELEVE + 5, 0));
    VERIFIER(ecran::meteo::instant_des_donnees(r) == 0); // jamais l'heure de réception
    r.donnees_s = RELEVE - 7200;
    VERIFIER(ecran::meteo::instant_des_donnees(r) == RELEVE - 7200);
    VERIFIER(ecran::meteo::synthetiser(r, RELEVE + 5, 0).maj_s == RELEVE - 7200);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(moins_d_un_jour_l_heure)                                                                                         \
    X(a_partir_d_un_jour_la_date)                                                                                      \
    X(sans_instant_la_phrase_courte)                                                                                   \
    X(la_plus_longue_tient_dans_sa_place)                                                                              \
    X(sans_reseau_l_essai_du_vaut_trois_echecs)                                                                        \
    X(une_coupure_entre_deux_essais_ne_compte_que_tant_qu_elle_dure)                                                   \
    X(une_vieille_reponse_est_datee_par_la_precedente)                                                                 \
    X(une_coupure_perime_la_meteo_a_trente_minutes)                                                                    \
    X(la_source_qui_se_dit_vieille_est_crue)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
