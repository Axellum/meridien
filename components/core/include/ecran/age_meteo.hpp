// Noyau pur : la seule phrase qui dit de quand date une météo périmée. L'accueil, le thème de l'horloge, la page Détails, les 72 heures,
// les 14 jours et la fenêtre d'un jour l'écrivent tous par ici (ADR-0052) : « Données de 7 h 52 · périmées » ; à partir de 24 heures,
// où une heure seule se lirait comme celle d'aujourd'hui, « Données du 24 décembre · périmées » ; « Données périmées » quand on ne sait
// pas de quand elles datent.
// C++17 standard, aucun include ESP-IDF ni LVGL ; évaluable à la compilation (test/host/test_age_meteo.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/accueil.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/i18n.hpp"
#include "ecran/visuel_dates.hpp"
#include "ecran/visuel_textes.hpp"

namespace ecran::age_meteo {

inline constexpr std::string_view PHRASE_COURTE = "Données périmées";
inline constexpr std::string_view PHRASE_HEURE = "Données de %s · périmées";
inline constexpr std::string_view PHRASE_DATE = "Données du %s · périmées";
inline constexpr std::int64_t HEURE_SEULE_MAX_S = 24 * 3600;
inline constexpr std::size_t CAP_PHRASE =
    72; // la plus longue des sept langues en tient moins de 60 (test_age_meteo.cpp)

// Écrit la phrase dans la langue. `donnees_s` : l'instant des données, UTC (0 : inconnu) ; `maintenant_s` : 0 si l'heure n'est pas
// sûre (la date est alors la seule façon sûre de le dire). Rend les octets écrits, 0 et sortie vide si la place manque.
constexpr std::size_t phrase_perimee(char *sortie, std::size_t capacite, std::int64_t donnees_s,
                                     std::int64_t maintenant_s, const heure::Fuseau &fuseau,
                                     i18n::Langue langue) noexcept {
    visuel::detail::Plume p{sortie, capacite};
    char quand[40] = {};
    std::string_view modele = PHRASE_COURTE;
    if (donnees_s > 0) {
        const heure::HeureLocale h = heure::en_heure_locale(donnees_s, fuseau);
        const std::int64_t age = maintenant_s - donnees_s;
        const bool heure_seule = maintenant_s > 0 && age >= 0 && age < HEURE_SEULE_MAX_S;
        const std::size_t n = heure_seule
                                  ? accueil::formater_heure_phrase(h, langue == i18n::Langue::Fr, quand, sizeof quand)
                                  : visuel::formater_jour_mois(langue, h, quand, sizeof quand);
        if (n > 0)
            modele = heure_seule ? PHRASE_HEURE : PHRASE_DATE;
    }
    const std::string_view texte = visuel::texte(modele, langue);
    const std::size_t marque = texte.find("%s");
    p.texte(texte.substr(0, marque));
    if (marque != std::string_view::npos) {
        p.texte(std::string_view(quand));
        p.texte(texte.substr(marque + 2));
    }
    return p.finir();
}

} // namespace ecran::age_meteo
