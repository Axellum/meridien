// Noyau pur : du `Releve` d'Open-Meteo à ce que l'appareil montre (température, min/max du jour, libellé français, « périmé »).
// C++17 standard, aucun include ESP-IDF, pas de flottant. `main/meteo_etat.cpp` n'ajoute que le passage des dixièmes aux
// `float` du contrat MeteoEtat et la copie dans la structure.
//
// Règle « périmé » de l'appareil (choix de cette session, à valider par Axel) :
//   - la réponse a plus de 2 h (DELAI_PERIME_APPAREIL_S) : périmée, même si les essais ne sont pas encore en échec ;
//   - 3 essais ratés de suite (ECHECS_POUR_PERIME) ET une réponse de plus de 30 min (AGE_PERIME_PAR_ECHECS_S, deux
//     rafraîchissements manqués) : périmée. L'âge évite d'alerter pour une box redémarrée il y a 4 minutes ;
//   - le réseau absent (AttenteReseau) vaut ces 3 échecs : Wi-Fi coupé, 30 min aussi ;
//   - la source dit elle-même que sa météo est vieille (`Releve::ancienne`) : périmée dès que les données ont plus de 30 min, ou
//     tout de suite si on ne sait pas de quand elles datent ;
//   - l'heure de l'appareil n'est pas réglée, ou a reculé de plus de 5 min depuis la réponse : on ne sait pas juger,
//     donc périmée (jamais « à jour » sur une supposition). Au démarrage, la météo du cache s'affiche donc marquée
//     périmée jusqu'à la première réponse SNTP.
// `valide` ne dépend pas de la fraîcheur : une météo périmée reste lisible, marquée `perime`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/meteo_openmeteo.hpp"
#include "ecran/meteo_wmo.hpp"

namespace ecran::meteo {

inline constexpr std::int64_t DELAI_PERIME_APPAREIL_S = 2 * 3600;
inline constexpr int ECHECS_POUR_PERIME = 3;
inline constexpr std::int64_t AGE_PERIME_PAR_ECHECS_S = 30 * 60;

constexpr bool est_perime(const Releve &r, std::int64_t maintenant_s, int echecs_consecutifs) noexcept {
    if (r.ancienne && (r.donnees_s <= 0 || maintenant_s - r.donnees_s > AGE_PERIME_PAR_ECHECS_S))
        return true; // la source elle-même la dit vieille
    if (fraicheur(r, maintenant_s, DELAI_PERIME_APPAREIL_S) != Fraicheur::Frais)
        return true; // périmée, très périmée, ou horloge incertaine
    const std::int64_t age = maintenant_s > r.recu_a_s ? maintenant_s - r.recu_a_s : 0;
    return echecs_consecutifs >= ECHECS_POUR_PERIME && age > AGE_PERIME_PAR_ECHECS_S;
}

// Une réponse que la source dit vieille est au moins aussi récente que la dernière réponse à jour du même service pour le même lieu,
// reçue à `a_jour_s` (0 : aucune). C'est ce qui la date quand la réponse ne le fait pas (vigie_point.hpp, dater_les_donnees) ; l'âge que
// la source donne est plus juste : une réponse « à jour » vient déjà d'un cache, et ses jours peuvent avoir six heures.
constexpr void dater_par_la_precedente(Releve &r, std::int64_t a_jour_s) noexcept {
    if (r.ancienne && !r.age_donne && a_jour_s > r.donnees_s && a_jour_s <= r.recu_a_s)
        r.donnees_s = a_jour_s;
}

// L'absence de réseau. Elle ne compte pas comme un échec (rien n'a été demandé, et le retour du réseau ne doit pas trouver un délai de
// réessai allongé), mais elle dit que la météo ne se renouvelle plus. Une minute de grâce : un Wi-Fi qui se raccroche ne périme rien.
// Quand un essai était dû (`essai_du`), c'est retenu jusqu'à la réponse suivante : le premier essai après le retour peut rater. Une
// coupure entre deux essais (une heure pour le NWS) ne compte que tant qu'elle dure.
inline constexpr std::int64_t GRACE_SANS_RESEAU_S = 60;

struct AttenteReseau {
    std::int64_t depuis_s = -1; // horloge monotone ; -1 : le réseau est là
    bool empeche = false;
    bool retenu = false;

    constexpr void sans_reseau(std::int64_t monotone_s, bool essai_du) noexcept {
        if (depuis_s < 0)
            depuis_s = monotone_s;
        if (monotone_s - depuis_s < GRACE_SANS_RESEAU_S)
            return;
        empeche = true;
        retenu = retenu || essai_du;
    }
    constexpr void reseau_revenu() noexcept {
        depuis_s = -1;
        empeche = retenu;
    }
    constexpr void meteo_recue() noexcept { *this = AttenteReseau{}; }
    // Le nombre d'échecs à donner à est_perime.
    constexpr int echecs(int echecs_consecutifs) const noexcept {
        return empeche && echecs_consecutifs < ECHECS_POUR_PERIME ? ECHECS_POUR_PERIME : echecs_consecutifs;
    }
};

struct Synthese {
    bool perime = false;
    std::int64_t maj_s = 0; // de quand datent les données (instant_des_donnees) ; 0 : inconnu
    std::int16_t temperature_dixiemes = 0;
    std::int16_t code_wmo = 0;
    bool jour = false;
    bool minmax_connus =
        false; // faux : pas de prévision pour ce jour ; min et max valent alors la température du moment
    std::int16_t min_dixiemes = 0;
    std::int16_t max_dixiemes = 0;
    std::string_view libelle{}; // texte statique (UTF-8), jamais un code
};

// `maintenant_s` : l'heure de l'appareil (UNIX, UTC). Le jour des min/max est celui qui contient `maintenant_s` ; à défaut
// (cache d'il y a plus de sept jours), celui de la mesure.
constexpr Synthese synthetiser(const Releve &r, std::int64_t maintenant_s, int echecs_consecutifs) noexcept {
    Synthese s;
    s.perime = est_perime(r, maintenant_s, echecs_consecutifs);
    s.maj_s = instant_des_donnees(r);
    s.temperature_dixiemes = r.temperature_dixiemes;
    s.code_wmo = r.code_wmo;
    s.jour = r.jour;
    s.libelle = decrire(r.code_wmo, r.jour).libelle;
    int i = index_du_jour(r, maintenant_s);
    if (i < 0)
        i = index_du_jour(r, r.instant_s);
    if (i >= 0) {
        s.minmax_connus = true;
        s.min_dixiemes = r.jours[i].min_dixiemes;
        s.max_dixiemes = r.jours[i].max_dixiemes;
    } else {
        s.min_dixiemes = r.temperature_dixiemes;
        s.max_dixiemes = r.temperature_dixiemes;
    }
    return s;
}

// Dixièmes -> texte français « -0,5 », « 11,6 » (virgule décimale, signe moins ASCII). Rend la longueur sans le zéro final, ou
// 0 si `capacite` est trop petite (rien n'est alors garanti dans `sortie`). Sert aux journaux : pas de printf("%f").
constexpr std::size_t ecrire_dixiemes(std::int32_t dixiemes, char *sortie, std::size_t capacite) noexcept {
    if (sortie == nullptr)
        return 0;
    std::int64_t a = dixiemes;
    const bool negatif = a < 0;
    if (negatif)
        a = -a;
    char chiffres[12] = {};
    int nb = 0;
    std::int64_t entier = a / 10;
    do {
        chiffres[nb++] = static_cast<char>('0' + entier % 10);
        entier /= 10;
    } while (entier > 0);
    const std::size_t besoin =
        (negatif ? 1U : 0U) + static_cast<std::size_t>(nb) + 2U + 1U; // signe, entier, « ,d », zéro
    if (capacite < besoin)
        return 0;
    std::size_t n = 0;
    if (negatif)
        sortie[n++] = '-';
    while (nb > 0)
        sortie[n++] = chiffres[--nb];
    sortie[n++] = ',';
    sortie[n++] = static_cast<char>('0' + a % 10);
    sortie[n] = '\0';
    return n;
}

} // namespace ecran::meteo
