// Tests du noyau pur : ce que la pastille de l'écran principal dit d'une alerte officielle (vigie_bandeau.hpp). Sur de VRAIES réponses de
// Vigie (donnees/vigie_*.inc, captées le 2026-11-07) et sur des alertes construites à la main pour les cas que le réel ne montre pas.
// Pas de static_assert : une `Alertes` pèse ≈ 70 Ko, trop pour une évaluation à la compilation ; seule l'exécution fait échouer.
#include <cstddef>
#include <cstring>
#include <string_view>

#include "ecran/vigie_alertes.hpp"
#include "ecran/vigie_bandeau.hpp"
#include "ecran/vigie_vue.hpp"
#include "mini.hpp"

using ecran::i18n::Langue;
using namespace ecran::vigie;

namespace {

using sv = std::string_view;

constexpr sv OSLO =
#include "donnees/vigie_oslo.inc"
    ;
constexpr sv LA_PALMA =
#include "donnees/vigie_la_palma.inc"
    ;
constexpr sv HAMBOURG =
#include "donnees/vigie_hambourg.inc"
    ;
constexpr sv LONDRES =
#include "donnees/vigie_londres.inc"
    ;

constexpr std::int64_t OSLO_S = 1794041558; // server_utc de la capture
constexpr std::int64_t LA_PALMA_S = 1794041552;
constexpr std::int64_t HAMBOURG_S = 1794041593;
constexpr std::int64_t LONDRES_S = 1794041564;

Alertes g_a; // espace de travail, hors pile

bool lire(sv json, Langue langue) { return analyser(json, ecran::i18n::code(langue), g_a) == Statut::Ok; }

void poser(char *dest, std::size_t cap, sv texte) {
    std::size_t n = texte.size() < cap - 1 ? texte.size() : cap - 1;
    std::memcpy(dest, texte.data(), n);
    dest[n] = '\0';
}

// Une alerte à la main : en vigueur sur toute la durée utile des essais (début 1000, fin 100000).
Alerte alerte(Niveau niveau, Phenomene p, sv titre, sv langue = "fr") {
    Alerte x;
    x.niveau = niveau;
    x.phenomene = p;
    x.debut = 1000;
    x.fin = 100000;
    if (!titre.empty()) {
        x.nb_textes = 1;
        poser(x.textes[0].langue, sizeof x.textes[0].langue, langue);
        poser(x.textes[0].titre, sizeof x.textes[0].titre, titre);
    }
    return x;
}

void a_la_main(std::initializer_list<Alerte> liste) {
    vider(g_a);
    g_a.statut = Statut::Ok;
    for (const Alerte &x : liste)
        g_a.alertes[g_a.nombre++] = x;
}

Bandeau bandeau_de(Langue langue, NiveauMin minimum = NiveauMin::Jaune) {
    const Vue v = composer(g_a, 5000, 4990, minimum);
    return composer_bandeau(g_a, v, langue);
}

int pas_d_alerte_pas_de_pastille() {
    a_la_main({});
    Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(!b.present && b.autres == 0 && b.texte[0] == '\0' && b.niveau == Niveau::Inconnu);

    VERIFIER(lire(HAMBOURG, Langue::Fr));
    b = composer_bandeau(g_a, composer(g_a, HAMBOURG_S, HAMBOURG_S, NiveauMin::Jaune), Langue::Fr);
    VERIFIER(!b.present && b.texte[0] == '\0');

    // Sept heures sans nouvelles : l'alerte d'Oslo, dont la fin est connue, garde sa pastille. Finie, ou à une heure inconnue : rien.
    VERIFIER(lire(OSLO, Langue::En));
    b = composer_bandeau(g_a, composer(g_a, OSLO_S + 7 * 3600, OSLO_S, NiveauMin::Jaune), Langue::En);
    VERIFIER(b.present && b.niveau == Niveau::Jaune);
    b = composer_bandeau(g_a, composer(g_a, OSLO_S + 30 * 86400, OSLO_S, NiveauMin::Jaune), Langue::En);
    VERIFIER(!b.present);
    b = composer_bandeau(g_a, composer(g_a, 0, OSLO_S, NiveauMin::Jaune), Langue::En);
    VERIFIER(!b.present);
    return 0;
}

int la_vraie_alerte_d_oslo_se_dit_avec_les_mots_de_l_emetteur() {
    VERIFIER(lire(OSLO, Langue::Fr));
    const Vue v = composer(g_a, OSLO_S, OSLO_S, NiveauMin::Jaune);
    VERIFIER(v.nombre == 1);
    const Bandeau b = composer_bandeau(g_a, v, Langue::Fr);
    VERIFIER(b.present && b.niveau == Niveau::Jaune && b.autres == 0);
    // Pas de texte français pour cette alerte : l'anglais de l'émetteur, tel quel.
    VERIFIER(sv(b.texte) ==
             "Ice, yellow level, Lowland areas and valleys in southeastern Norway, 2026-11-06T15:00:00+00:00, "
             "2026-11-09T10:00:00+00:00");
    VERIFIER(b.empreinte != 0 &&
             b.empreinte != empreinte(g_a, v, "fr")); // celle de la page, plus le texte de la pastille
    VERIFIER(b.empreinte == composer_bandeau(g_a, v, Langue::Fr).empreinte);
    return 0;
}

int les_alertes_de_la_palma_disent_la_plus_grave_et_comptent_les_autres() {
    VERIFIER(lire(LA_PALMA, Langue::Fr));
    // À l'instant de la capture, aucune des neuf n'a commencé (la première commence à 1794052800) : pas de pastille.
    VERIFIER(!composer_bandeau(g_a, composer(g_a, LA_PALMA_S, LA_PALMA_S, NiveauMin::Jaune), Langue::Fr).present);

    // 1794086000 : trois avertissements orange (début 1794085200, fin 1794095999) et un jaune sont en vigueur ; les quatre autres
    // commencent à 1794096000, le jaune de 1794052800 a fini à 1794085199 (même lecture que le contrôle Python, attendu_vigie_la_palma.inc).
    const std::int64_t t = 1794086000;
    Vue v = composer(g_a, t, t, NiveauMin::Jaune);
    VERIFIER(v.nombre == 4);
    Bandeau b = composer_bandeau(g_a, v, Langue::Fr);
    VERIFIER(b.present && b.niveau == Niveau::Orange && b.autres == 3 && b.texte[0] != '\0');
    VERIFIER(b.niveau == g_a.alertes[v.indices[0]].niveau);

    // Un niveau minimal plus haut retire des alertes, et le compte avec.
    v = composer(g_a, t, t, NiveauMin::Orange);
    b = composer_bandeau(g_a, v, Langue::Fr);
    VERIFIER(v.nombre == 3 && b.present && b.niveau == Niveau::Orange && b.autres == 2);
    v = composer(g_a, t, t, NiveauMin::Rouge);
    VERIFIER(!composer_bandeau(g_a, v, Langue::Fr).present);
    return 0;
}

int londres_dit_son_brouillard_en_anglais_quand_l_ecran_est_en_allemand() {
    VERIFIER(lire(LONDRES, Langue::De));
    const Vue v = composer(g_a, LONDRES_S, LONDRES_S, NiveauMin::Jaune);
    VERIFIER(v.nombre == 1);
    const Bandeau b = composer_bandeau(g_a, v, Langue::De);
    VERIFIER(b.present && b.niveau == Niveau::Jaune);
    VERIFIER(b.texte[0] != '\0');
    return 0;
}

int sans_mot_de_l_emetteur_la_pastille_prend_les_mots_de_vigie_dans_la_langue_de_l_ecran() {
    a_la_main({alerte(Niveau::Orange, Phenomene::Pluie, "")});
    Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(b.present && sv(b.texte) == "Pluie \xC2\xB7 Orange");
    b = bandeau_de(Langue::En);
    VERIFIER(sv(b.texte) == "Rain \xC2\xB7 Orange");
    b = bandeau_de(Langue::Tr);
    VERIFIER(sv(b.texte) == "Yağmur \xC2\xB7 Turuncu");
    // Niveau inconnu : le niveau n'est pas écrit, seul le phénomène l'est.
    a_la_main({alerte(Niveau::Inconnu, Phenomene::Vent, "")});
    b = bandeau_de(Langue::De);
    VERIFIER(b.present && sv(b.texte) == "Wind" && b.niveau == Niveau::Inconnu);
    return 0;
}

int l_evenement_puis_le_phenomene_d_origine_passent_avant_les_mots_de_vigie() {
    Alerte x = alerte(Niveau::Jaune, Phenomene::Brouillard, "");
    poser(x.evenement, sizeof x.evenement, "Niebla");
    poser(x.phenomene_original, sizeof x.phenomene_original, "Fog");
    a_la_main({x});
    Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(sv(b.texte) == "Niebla");
    x.evenement[0] = '\0';
    a_la_main({x});
    b = bandeau_de(Langue::Fr);
    VERIFIER(sv(b.texte) == "Fog");
    return 0;
}

int le_titre_choisit_la_langue_de_l_ecran_puis_l_anglais() {
    Alerte x = alerte(Niveau::Jaune, Phenomene::Vent, "Vent violent", "fr");
    x.nb_textes = 2;
    poser(x.textes[1].langue, sizeof x.textes[1].langue, "en");
    poser(x.textes[1].titre, sizeof x.textes[1].titre, "Severe wind");
    a_la_main({x});
    VERIFIER(sv(bandeau_de(Langue::Fr).texte) == "Vent violent");
    VERIFIER(sv(bandeau_de(Langue::En).texte) == "Severe wind");
    VERIFIER(sv(bandeau_de(Langue::Nl).texte) == "Severe wind"); // pas de néerlandais : l'anglais
    return 0;
}

int la_pastille_tient_sur_une_ligne_sans_changer_un_mot() {
    a_la_main({alerte(Niveau::Jaune, Phenomene::Vent, "  Vent\nviolent\r\n\tsur   la c\xC3\xB4te  ")});
    const Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(sv(b.texte) == "Vent violent sur la c\xC3\xB4te"); // un seul espace, rien aux bords, l'accent est resté
    return 0;
}

int un_titre_fait_de_blancs_se_replie_sur_les_mots_de_vigie() {
    a_la_main({alerte(Niveau::Rouge, Phenomene::Orage, " \n\t ")});
    const Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(b.present && sv(b.texte) == "Orage \xC2\xB7 Rouge");
    return 0;
}

int la_plus_grave_est_celle_qui_parle_et_les_autres_se_comptent() {
    a_la_main({alerte(Niveau::Jaune, Phenomene::Vent, "Vent jaune"),
               alerte(Niveau::Rouge, Phenomene::Orage, "Orage rouge"),
               alerte(Niveau::Orange, Phenomene::Pluie, "Pluie orange")});
    Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(b.present && b.niveau == Niveau::Rouge && sv(b.texte) == "Orage rouge" && b.autres == 2);
    // À partir d'orange, le jaune n'entre plus : une de moins.
    b = bandeau_de(Langue::Fr, NiveauMin::Orange);
    VERIFIER(b.niveau == Niveau::Rouge && b.autres == 1);
    // À partir de rouge, elle est seule.
    b = bandeau_de(Langue::Fr, NiveauMin::Rouge);
    VERIFIER(b.niveau == Niveau::Rouge && b.autres == 0);
    return 0;
}

int une_alerte_pas_encore_commencee_ou_deja_finie_ne_fait_pas_de_pastille() {
    Alerte x = alerte(Niveau::Orange, Phenomene::Vent, "Vent");
    x.debut = 6000; // commence après « maintenant » (5000)
    a_la_main({x});
    VERIFIER(!bandeau_de(Langue::Fr).present);
    x.debut = 1000;
    x.fin = 5000; // finit à « maintenant » : la fin est exclue
    a_la_main({x});
    VERIFIER(!bandeau_de(Langue::Fr).present);
    x.fin = 5001;
    a_la_main({x});
    VERIFIER(bandeau_de(Langue::Fr).present);
    return 0;
}

int l_empreinte_change_avec_la_langue_le_niveau_et_le_texte() {
    a_la_main({alerte(Niveau::Orange, Phenomene::Vent, "Vent")});
    const std::uint32_t base = bandeau_de(Langue::Fr).empreinte;
    VERIFIER(base == bandeau_de(Langue::Fr).empreinte);
    a_la_main({alerte(Niveau::Rouge, Phenomene::Vent, "Vent")});
    VERIFIER(base != bandeau_de(Langue::Fr).empreinte);
    a_la_main({alerte(Niveau::Orange, Phenomene::Vent, "Vents")});
    VERIFIER(base != bandeau_de(Langue::Fr).empreinte);
    // Une alerte de plus, même moins grave : le compte « +1 » change.
    a_la_main({alerte(Niveau::Orange, Phenomene::Vent, "Vent"), alerte(Niveau::Jaune, Phenomene::Pluie, "Pluie")});
    VERIFIER(base != bandeau_de(Langue::Fr).empreinte);
    // Un changement que seule la page montre (la description de l'émetteur) change aussi l'empreinte : la page n'est pas bâtie sur une
    // description périmée sous prétexte que la pastille, elle, n'a pas changé.
    Alerte y = alerte(Niveau::Orange, Phenomene::Vent, "Vent");
    poser(y.textes[0].description, sizeof y.textes[0].description, "Rafales jusqu'a 90 km/h");
    a_la_main({y});
    VERIFIER(sv(bandeau_de(Langue::Fr).texte) == "Vent");
    VERIFIER(base != bandeau_de(Langue::Fr).empreinte);
    // Sans mot de l'émetteur, les mots de Vigie suivent la langue : l'empreinte aussi (sinon la pastille resterait dans l'ancienne langue).
    a_la_main({alerte(Niveau::Orange, Phenomene::Vent, "")});
    const std::uint32_t derive_fr = bandeau_de(Langue::Fr).empreinte;
    VERIFIER(derive_fr != bandeau_de(Langue::En).empreinte);
    return 0;
}

int la_copie_d_une_ligne_garde_la_place_du_zero_final() {
    // Un octet-témoin juste après la capacité : la copie ne l'écrase pas, pas même avec le zéro final.
    char tampon[16];
    for (char &c : tampon)
        c = '#';
    const std::size_t n = detail::une_ligne(sv("abcdefghijkl"), tampon, 8);
    VERIFIER(n == 7 && sv(tampon, 7) == "abcdefg" && tampon[7] == '\0' && tampon[8] == '#');
    // L'espace posé avant un mot compte dans la place : « abcdef gh » ne peut pas y mettre l'espace ET le « g » (il manquerait le zéro).
    for (char &c : tampon)
        c = '#';
    VERIFIER(detail::une_ligne(sv("abcdef gh"), tampon, 8) == 6 && sv(tampon, 6) == "abcdef" && tampon[6] == '\0' &&
             tampon[8] == '#');
    // Pas de sortie ou pas de place : rien d'écrit.
    for (char &c : tampon)
        c = '#';
    VERIFIER(detail::une_ligne(sv("abc"), tampon, 0) == 0 &&
             tampon[0] == '#'); // avant le cas nul : sans garde, celui-ci échoue sans planter
    VERIFIER(detail::une_ligne(sv("abc"), nullptr, 8) == 0);
    return 0;
}

int la_fenetre_de_l_alerte_vient_de_son_debut_et_de_sa_fin_ou_de_leurs_reperes() {
    // `alerte()` pose début 1000 et fin 100000 : ce sont eux que la pastille reprend
    a_la_main({alerte(Niveau::Jaune, Phenomene::Vent, "Vent violent")});
    Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(b.present && b.debut_s == 1000 && b.fin_s == 100000);
    // sans `debut` ni `fin`, l'instant d'effet (effective) et la fin de validité (expires) les remplacent
    Alerte x = alerte(Niveau::Jaune, Phenomene::Vent, "Vent violent");
    x.debut.reset();
    x.fin.reset();
    x.effectif = 1200;
    x.expire = 90000;
    a_la_main({x});
    b = bandeau_de(Langue::Fr);
    VERIFIER(b.present && b.debut_s == 1200 && b.fin_s == 90000);
    // `debut` l'emporte sur `effectif`, `fin` sur `expire`
    x.debut = 1100;
    x.fin = 80000;
    a_la_main({x});
    b = bandeau_de(Langue::Fr);
    VERIFIER(b.debut_s == 1100 && b.fin_s == 80000);
    // aucun repère : inconnus (0)
    Alerte y = alerte(Niveau::Jaune, Phenomene::Vent, "Vent violent");
    y.debut = 1000; // l'alerte doit être en vigueur pour avoir une pastille ; la fin, elle, est inconnue
    y.fin.reset();
    y.expire.reset();
    a_la_main({y});
    b = bandeau_de(Langue::Fr);
    VERIFIER(b.present && b.debut_s == 1000 && b.fin_s == 0);
    return 0;
}

int l_empreinte_de_la_pastille_suit_la_fenetre_meme_quand_la_page_ne_la_voit_pas() {
    // deux alertes qui ne diffèrent que par `effectif` (début de repli) : la page n'en voit pas la différence, la pastille si
    Alerte x = alerte(Niveau::Jaune, Phenomene::Vent, "Vent violent");
    x.debut.reset();
    x.effectif = 1200;
    a_la_main({x});
    const Bandeau a = bandeau_de(Langue::Fr);
    x.effectif = 1300;
    a_la_main({x});
    const Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(a.present && b.present && a.debut_s == 1200 && b.debut_s == 1300);
    VERIFIER(a.empreinte != b.empreinte);
    return 0;
}

int la_pastille_ne_depasse_jamais_son_tampon() {
    char long_titre[BANDEAU_TEXTE_CAP + 40];
    for (std::size_t i = 0; i + 1 < sizeof long_titre; ++i)
        long_titre[i] = (i % 7 == 6) ? ' ' : 'a';
    long_titre[sizeof long_titre - 1] = '\0';
    a_la_main({alerte(Niveau::Jaune, Phenomene::Vent, long_titre)});
    const Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(b.present);
    VERIFIER(std::strlen(b.texte) < BANDEAU_TEXTE_CAP);
    VERIFIER(b.texte[0] == 'a');
    return 0;
}

int les_rubans_des_frises_incluent_les_alertes_a_venir() {
    Alerte en_cours = alerte(Niveau::Jaune, Phenomene::Pluie, "Pluie");
    en_cours.debut = 1000;
    en_cours.fin = 8000;
    Alerte future = alerte(Niveau::Orange, Phenomene::Vent, "Vent");
    future.debut = 10000; // à venir (maintenant = 5000)
    future.fin = 20000;
    Alerte finie = alerte(Niveau::Rouge, Phenomene::Orage, "Orage");
    finie.debut = 1000;
    finie.fin = 5000; // fin exclue : terminée
    Alerte verte = alerte(Niveau::Vert, Phenomene::Autre, "Vert");
    Alerte annulee = alerte(Niveau::Rouge, Phenomene::Crue, "Crue");
    annulee.etat = Etat::Annule;
    a_la_main({en_cours, future, finie, verte, annulee});

    const AlertesFrises f = composer_frises(g_a, 5000, 4990, NiveauMin::Jaune);
    VERIFIER(f.nombre == 2);
    // Triées par gravité : Orange (future) avant Jaune (en cours).
    VERIFIER(f.alertes[0].niveau == Niveau::Orange && f.alertes[0].phenomene == Phenomene::Vent &&
             f.alertes[0].debut_s == 10000 && f.alertes[0].fin_s == 20000);
    VERIFIER(f.alertes[1].niveau == Niveau::Jaune && f.alertes[1].phenomene == Phenomene::Pluie &&
             f.alertes[1].debut_s == 1000 && f.alertes[1].fin_s == 8000);
    VERIFIER(f.empreinte != 0);
    VERIFIER(niveau_max_sur(f, 5000, 6000) == Niveau::Jaune);
    VERIFIER(niveau_max_sur(f, 8000, 10000) == Niveau::Inconnu); // trou entre les deux
    VERIFIER(niveau_max_sur(f, 10000, 11000) == Niveau::Orange);
    VERIFIER(niveau_max_sur(f, 20000, 21000) == Niveau::Inconnu);
    // Toutes finies : rien.
    VERIFIER(composer_frises(g_a, 5000 + 7 * 3600, 5000, NiveauMin::Jaune).nombre == 0);
    // Niveau minimal Orange : seule l'alerte orange reste.
    const AlertesFrises fo = composer_frises(g_a, 5000, 4990, NiveauMin::Orange);
    VERIFIER(fo.nombre == 1 && fo.alertes[0].niveau == Niveau::Orange);
    VERIFIER(fo.empreinte != f.empreinte);
    // Repli depuis Bandeau.
    const Bandeau b = bandeau_de(Langue::Fr);
    VERIFIER(b.phenomene == Phenomene::Pluie);
    const AlertesFrises fb = depuis_bandeau(b);
    VERIFIER(fb.nombre == 1 && fb.alertes[0].niveau == Niveau::Jaune && fb.alertes[0].phenomene == Phenomene::Pluie &&
             fb.alertes[0].debut_s == 1000 && fb.alertes[0].fin_s == 8000);
    return 0;
}

int les_rubans_gardent_apres_six_heures_l_alerte_dont_la_fin_est_connue() {
    Alerte longue = alerte(Niveau::Orange, Phenomene::Vent, "Vent");
    longue.debut = 1000;
    longue.fin = 100000;
    Alerte sans_fin = alerte(Niveau::Jaune, Phenomene::Pluie, "Pluie");
    sans_fin.debut = 1000;
    sans_fin.fin.reset();
    sans_fin.expire.reset();
    a_la_main({longue, sans_fin});
    VERIFIER(composer_frises(g_a, 5000 + AGE_MAX_S, 5000, NiveauMin::Jaune).nombre == 2);
    const AlertesFrises f = composer_frises(g_a, 5000 + AGE_MAX_S + 1, 5000, NiveauMin::Jaune);
    VERIFIER(f.nombre == 1 && f.alertes[0].niveau == Niveau::Orange && f.alertes[0].fin_s == 100000);
    VERIFIER(composer_frises(g_a, 4999, 5000, NiveauMin::Jaune).nombre == 0); // reçue « dans le futur »
    return 0;
}

int les_pistes_et_alertes_actives_gerent_plusieurs_alertes() {
    AlertesFrises f = {};
    // 0 alerte.
    VERIFIER(pistes_alertes(f, 0, 1000).nb_pistes == 0);
    std::uint8_t act[ALERTES_MAX] = {};
    VERIFIER(alertes_actives_sur(f, 0, 1000, act, ALERTES_MAX) == 0);

    // 1 alerte.
    f.nombre = 1;
    f.alertes[0] = {Niveau::Jaune, Phenomene::Vent, 100, 300};
    auto p = pistes_alertes(f, 0, 1000);
    VERIFIER(p.nb_pistes == 1 && p.visible[0] && p.piste[0] == 0);

    // 2 alertes séquentielles : partagent la piste 0.
    f.nombre = 2;
    f.alertes[1] = {Niveau::Jaune, Phenomene::Pluie, 300, 500};
    p = pistes_alertes(f, 0, 1000);
    VERIFIER(p.nb_pistes == 1 && p.piste[0] == 0 && p.piste[1] == 0);

    // 2 puis 3 chevauchantes, puis 4e chevauchante (reste à 3 pistes, piste 2) + 1 future libre (réutilise piste 0).
    f = AlertesFrises{};
    f.nombre = 5;
    f.alertes[0] = {Niveau::Rouge, Phenomene::Pluie, 100, 400};
    f.alertes[1] = {Niveau::Orange, Phenomene::Vent, 150, 450};
    f.alertes[2] = {Niveau::Orange, Phenomene::Orage, 200, 500};
    f.alertes[3] = {Niveau::Jaune, Phenomene::Cotier, 250, 350};
    f.alertes[4] = {Niveau::Jaune, Phenomene::Brouillard, 600, 800};
    p = pistes_alertes(f, 0, 1000);
    VERIFIER(p.nb_pistes == 3);
    VERIFIER(p.visible[0] && p.piste[0] == 0);
    VERIFIER(p.visible[1] && p.piste[1] == 1);
    VERIFIER(p.visible[2] && p.piste[2] == 2);
    VERIFIER(p.visible[3] && p.piste[3] == 2);
    VERIFIER(p.visible[4] && p.piste[4] == 0);

    // alertes_actives_sur : plusieurs phénomènes par ordre de gravité, dédoublonnage par phénomène, hors fenêtre exclu.
    f = AlertesFrises{};
    f.nombre = 5;
    f.alertes[0] = {Niveau::Rouge, Phenomene::Pluie, 100, 400};
    f.alertes[1] = {Niveau::Orange, Phenomene::Vent, 100, 400};
    f.alertes[2] = {Niveau::Jaune, Phenomene::Pluie, 100, 400}; // doublon de phénomène (moins grave)
    f.alertes[3] = {Niveau::Jaune, Phenomene::Inconnu, 100, 400};
    f.alertes[4] = {Niveau::Jaune, Phenomene::Autre, 100, 400}; // doublon d'Inconnu/Autre
    const std::size_t n = alertes_actives_sur(f, 200, 300, act, ALERTES_MAX);
    VERIFIER(n == 3 && act[0] == 0 && act[1] == 1 && act[2] == 3);
    VERIFIER(alertes_actives_sur(f, 400, 500, act, ALERTES_MAX) == 0);
    VERIFIER(alertes_actives_sur(f, 0, 100, act, ALERTES_MAX) == 0);
    return 0;
}

int un_niveau_inconnu_a_son_ruban_et_son_badge() {
    // Au réglage « jaune », un niveau que Vigie n'a pas reconnu est gardé, après tous les autres.
    a_la_main({alerte(Niveau::Inconnu, Phenomene::Vent, "Vent"), alerte(Niveau::Jaune, Phenomene::Pluie, "Pluie")});
    for (std::size_t i = 0; i < 2; ++i) {
        g_a.alertes[i].debut = 1000;
        g_a.alertes[i].fin = 5000;
    }
    AlertesFrises f = composer_frises(g_a, 2000, 2000, NiveauMin::Jaune);
    VERIFIER(f.nombre == 2 && f.alertes[1].niveau == Niveau::Inconnu);
    std::uint8_t act[ALERTES_MAX] = {};
    VERIFIER(alertes_actives_sur(f, 2000, 3000, act, ALERTES_MAX) == 2 && act[1] == 1);
    const PistesAlertes p = pistes_alertes(f, 0, 9000);
    VERIFIER(p.nb_pistes == 2 && p.visible[1] && p.piste[1] == 1);
    // Aux réglages « orange » et « rouge », il ne passe pas.
    VERIFIER(composer_frises(g_a, 2000, 2000, NiveauMin::Orange).nombre == 0);
    // Seul, on peut le toucher pendant sa fenêtre, et seulement là ; un niveau vert ne se dessine jamais.
    f = AlertesFrises{};
    f.nombre = 1;
    f.alertes[0] = {Niveau::Inconnu, Phenomene::Vent, 100, 300};
    VERIFIER(alerte_sur(f, 0, 101) && alerte_sur(f, 299, 400) && niveau_max_sur(f, 0, 400) == Niveau::Inconnu);
    VERIFIER(!alerte_sur(f, 0, 100) && !alerte_sur(f, 300, 400) && !alerte_sur(f, 200, 200));
    f.alertes[0] = {Niveau::Inconnu, Phenomene::Vent, 0, 0}; // début et fin inconnus : partout
    VERIFIER(alerte_sur(f, 5000, 6000));
    f.alertes[0] = {Niveau::Vert, Phenomene::Vent, 100, 300};
    VERIFIER(!alerte_sur(f, 0, 400) && pistes_alertes(f, 0, 400).nb_pistes == 0);
    VERIFIER(alertes_actives_sur(f, 0, 400, act, ALERTES_MAX) == 0 && !alerte_sur(AlertesFrises{}, 0, 400));
    return 0;
}

AlertesFrises bornees(AlertesFrises f, std::int64_t maintenant_s) {
    borner_sans_fin(f, maintenant_s);
    return f;
}

int sans_fin_communiquee_une_alerte_se_dessine_trente_heures() {
    constexpr std::int64_t H = 3600;
    constexpr std::int64_t M = 1000 * H + 720; // 12 minutes après l'heure pleine
    constexpr std::int64_t FIN = 1030 * H;
    AlertesFrises f;
    f.nombre = 1;
    // En cours, début connu ou non (Vigicrues n'écrit ni début ni fin) : 30 h à partir de l'heure en cours, pas une de plus.
    for (const std::int64_t debut : {std::int64_t{0}, 900 * H, 1000 * H}) {
        f.alertes[0] = {Niveau::Orange, Phenomene::Crue, debut, 0};
        const AlertesFrises b = bornees(f, M);
        VERIFIER(b.nombre == 1 && b.alertes[0].debut_s == debut && b.alertes[0].fin_s == FIN);
        VERIFIER(alerte_sur(b, M, M + H) && niveau_max_sur(b, FIN - H, FIN) == Niveau::Orange);
        VERIFIER(!alerte_sur(b, FIN, FIN + H) && niveau_max_sur(b, FIN, FIN + H) == Niveau::Inconnu);
    }
    // Le dessin ne change qu'à l'heure suivante ; tant que la source la donne, la limite avance avec elle.
    f.alertes[0].debut_s = 0;
    const AlertesFrises b = bornees(f, M);
    VERIFIER(b.empreinte != f.empreinte && b.empreinte == bornees(f, 1001 * H - 1).empreinte);
    VERIFIER(b.empreinte != bornees(f, 1001 * H).empreinte);
    VERIFIER(bornees(f, 1001 * H).alertes[0].fin_s == FIN + H);
    // À venir dans deux jours : 30 h à partir de son début, elle ne disparaît pas.
    f.alertes[0].debut_s = 1048 * H + 60;
    VERIFIER(bornees(f, M).alertes[0].fin_s == 1078 * H + 60);
    // Elle commence à 12 h 20 (par exemple) : la limite ne recule jamais, et n'avance pas de plus d'une heure à la fois.
    f.alertes[0].debut_s = 1010 * H + 1200;
    std::int64_t avant = bornees(f, 1009 * H).alertes[0].fin_s;
    VERIFIER(avant == 1040 * H + 1200);
    for (std::int64_t m = 1009 * H; m <= 1013 * H; m += 60) {
        const std::int64_t fin = bornees(f, m).alertes[0].fin_s;
        VERIFIER(fin >= avant && fin - avant <= H && (m >= 1011 * H || fin == avant));
        avant = fin;
    }
    VERIFIER(avant == 1043 * H);
    // Une fin connue ne change pas, même au-delà de 30 h ; sans heure, rien n'est borné.
    f.nombre = 2;
    f.alertes[0] = {Niveau::Rouge, Phenomene::Vent, 0, 1060 * H};
    f.alertes[1] = {Niveau::Jaune, Phenomene::Pluie, 0, 0};
    const AlertesFrises d = bornees(f, M);
    VERIFIER(d.alertes[0].fin_s == 1060 * H && d.alertes[0].debut_s == 0 && d.alertes[1].fin_s == FIN);
    VERIFIER(bornees(f, 0).alertes[1].fin_s == 0);
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(pas_d_alerte_pas_de_pastille)                                                                                    \
    X(la_vraie_alerte_d_oslo_se_dit_avec_les_mots_de_l_emetteur)                                                       \
    X(les_alertes_de_la_palma_disent_la_plus_grave_et_comptent_les_autres)                                             \
    X(londres_dit_son_brouillard_en_anglais_quand_l_ecran_est_en_allemand)                                             \
    X(sans_mot_de_l_emetteur_la_pastille_prend_les_mots_de_vigie_dans_la_langue_de_l_ecran)                            \
    X(l_evenement_puis_le_phenomene_d_origine_passent_avant_les_mots_de_vigie)                                         \
    X(le_titre_choisit_la_langue_de_l_ecran_puis_l_anglais)                                                            \
    X(la_pastille_tient_sur_une_ligne_sans_changer_un_mot)                                                             \
    X(un_titre_fait_de_blancs_se_replie_sur_les_mots_de_vigie)                                                         \
    X(la_plus_grave_est_celle_qui_parle_et_les_autres_se_comptent)                                                     \
    X(une_alerte_pas_encore_commencee_ou_deja_finie_ne_fait_pas_de_pastille)                                           \
    X(l_empreinte_change_avec_la_langue_le_niveau_et_le_texte)                                                         \
    X(la_copie_d_une_ligne_garde_la_place_du_zero_final)                                                               \
    X(la_fenetre_de_l_alerte_vient_de_son_debut_et_de_sa_fin_ou_de_leurs_reperes)                                      \
    X(l_empreinte_de_la_pastille_suit_la_fenetre_meme_quand_la_page_ne_la_voit_pas)                                    \
    X(la_pastille_ne_depasse_jamais_son_tampon)                                                                        \
    X(les_rubans_des_frises_incluent_les_alertes_a_venir)                                                              \
    X(les_rubans_gardent_apres_six_heures_l_alerte_dont_la_fin_est_connue)                                             \
    X(les_pistes_et_alertes_actives_gerent_plusieurs_alertes)                                                          \
    X(un_niveau_inconnu_a_son_ruban_et_son_badge)                                                                      \
    X(sans_fin_communiquee_une_alerte_se_dessine_trente_heures)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
