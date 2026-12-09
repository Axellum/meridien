// Écran principal, accueil : le mode automatique (pastille, bande des jours ; ADR-0023).
#include "ui_principal_interne.h"

namespace ecran {
namespace principal {

// ---- le mode automatique : la pastille, la bande des jours (ADR-0023) ------------------------------------------------------------

// La teinte de la pastille du mode : un RÔLE du thème (le noyau dit le ton, jamais une couleur).
std::uint32_t teinte_du_mode(const ThemePrincipal &t) {
    switch (accueil::ton_de(g.mode.raison)) {
    case accueil::Ton::Pluie:
        return t.pluie;
    case accueil::Ton::Alerte:
        return g.e.bandeau.present ? couleur_officielle(t, static_cast<int>(g.e.bandeau.niveau)) : t.avertissement;
    case accueil::Ton::Epingle:
        return t.accent;
    case accueil::Ton::Neutre:
        break;
    }
    return t.texte_3;
}

// La pastille « Auto · pluie proche » à côté du lieu, suivie de « Auto en pause » quand un profil est épinglé. Rend le bord droit de ce
// qui a été dessiné (0 : rien, faute de place). Le texte est coupé par « … » plutôt que de déborder.
int dessiner_pastille_mode(const Ctx &c, int x, int largeur_max) {
    const int h = px(36);
    const int pad = px(14);
    if (largeur_max < px(90)) {
        return 0;
    }
    const ThemePrincipal &t = *g.theme;
    const int centre = c.y + c.h / 2;
    const char *phrase = texte_principal::t(accueil::phrase_pastille(g.mode.raison, g.mode.profil));
    const Ajuste a = ajuster({&g.petit, &g.mini}, phrase, largeur_max - 2 * pad);
    const int w_texte = std::min(largeur_max - 2 * pad, dz::largeur_texte(*a.police, a.texte));
    const int w = w_texte + 2 * pad;
    fond_de_puce(c.pc, x, centre - h / 2, w, h, teinte_du_mode(t), 51, 166);
    dz::texte(c.pc, *a.police, a.texte, x + pad, centre - dz::hauteur_ligne(*a.police) / 2, w_texte + px(4),
              LV_TEXT_ALIGN_LEFT, t.texte);
    int fin = x + w;
    if (g.mode.epingle) {
        const char *pause = texte_principal::t(accueil::PHRASE_AUTO_EN_PAUSE);
        const int w_pause = dz::largeur_texte(g.mini, pause);
        const int x_pause = fin + px(12);
        if (x_pause + w_pause <= x + largeur_max) {
            dz::texte(c.pc, g.mini, pause, x_pause, centre - dz::hauteur_ligne(g.mini) / 2, w_pause + px(4),
                      LV_TEXT_ALIGN_LEFT, t.texte_3);
            fin = x_pause + w_pause;
        }
    }
    return fin;
}

// La pastille « +1,0° sur la normale » (ADR-0029) à droite de celle du mode. Rend le bord droit de ce qui a été dessiné (0 : rien, faute
// de verdict ou de place). Jamais coupée par « … » : une phrase de normale tronquée dirait autre chose ; si même la plus petite police (20 px de référence) ne
// tient pas, elle n'est pas dessinée (le lieu et le mode passent avant).
bool phrase_normale(char *phrase, std::size_t n, std::uint32_t *teinte) {
    const climat::Verdict &v = g.e.normale;
    if (v.etat == climat::Etat::Aucun) {
        return false;
    }
    char ecart[16];
    const char sep = i18n::langue_courante() == i18n::Langue::En ? '.' : ',';
    switch (v.etat) {
    case climat::Etat::AuDessus:
    case climat::Etat::EnDessous:
        climat::ecrire_ecart(v.ecart_dix, sep, ecart, sizeof ecart);
        std::snprintf(
            phrase, n,
            texte_principal::t(v.etat == climat::Etat::AuDessus ? "%s° sur la normale" : "%s° sous la normale"), ecart);
        break;
    case climat::Etat::Normal:
        std::snprintf(phrase, n, "%s", texte_principal::t("Dans la normale"));
        break;
    case climat::Etat::RecordChaud:
        std::snprintf(phrase, n, "%s", texte_principal::t("Record de chaleur battu"));
        break;
    case climat::Etat::RecordFroid:
        std::snprintf(phrase, n, "%s", texte_principal::t("Record de froid battu"));
        break;
    case climat::Etat::Aucun:
        return false;
    }
    const ThemePrincipal &t = *g.theme;
    *teinte = t.texte_3;
    if (v.etat == climat::Etat::AuDessus || v.etat == climat::Etat::RecordChaud) {
        *teinte = t.avertissement;
    } else if (v.etat == climat::Etat::EnDessous || v.etat == climat::Etat::RecordFroid) {
        *teinte = t.pluie;
    }
    return true;
}

int dessiner_pastille_normale(const Ctx &c, int x, int largeur_max) {
    char phrase[96];
    std::uint32_t teinte = 0;
    if (!phrase_normale(phrase, sizeof phrase, &teinte)) {
        return 0;
    }
    const int h = px(32);
    const int pad = px(11);
    // Trois tailles, la plus grande qui tient (la pastille du mode a déjà pris sa place : le lieu et le mode passent avant).
    const dz::Police *police = &g.petit;
    if (dz::largeur_texte(*police, phrase) + 2 * pad > largeur_max) {
        police = &g.mini;
    }
    if (dz::largeur_texte(*police, phrase) + 2 * pad > largeur_max) {
        police = &g.micro;
    }
    const int w_texte = dz::largeur_texte(*police, phrase);
    if (w_texte + 2 * pad > largeur_max) {
        return 0;
    }
    const ThemePrincipal &t = *g.theme;
    const int centre = c.y + c.h / 2;
    const int w = w_texte + 2 * pad;
    fond_de_puce(c.pc, x, centre - h / 2, w, h, teinte, 51, 166);
    dz::texte(c.pc, *police, phrase, x + pad, centre - dz::hauteur_ligne(*police) / 2, w_texte + px(4),
              LV_TEXT_ALIGN_LEFT, t.texte);
    return x + w;
}

const char *texte_force_pluie(accueil::NiveauPluie n) {
    switch (n) {
    case accueil::NiveauPluie::FAIBLE:
        return texte_principal::t("Pluie faible");
    case accueil::NiveauPluie::MOYEN:
        return texte_principal::t("Pluie modérée");
    case accueil::NiveauPluie::FORT:
        break;
    }
    return texte_principal::t("Pluie forte");
}

// Les cinq jours réduits à une bande (composition d'alerte) : le nom du jour, l'icône, la maximale et la minimale. Pas de ruban, de
// vent ni de pluie : la place est donnée à l'alerte.
void dessiner_bande_jours(const Ctx &c) {
    const ThemePrincipal &t = theme_meteo();
    const VueMeteo &m = g.e.meteo;
    carte_de_verre(c, px(28));
    const int debut = premier_jour();
    const int n = std::min(COLONNES_JOURS, m.nb_jours - debut);
    if (n <= 0) {
        return;
    }
    const JourPrevu *jours = m.jours + debut;
    const std::int64_t numero_aujourdhui = ecran::heure::numero_jour_local(g.e.maintenant_s, fuseau());
    const int x0 = c.x + px(24);
    const int largeur = c.w - 2 * px(24);
    const int pas = largeur / n;
    const bool large = pas >= px(200);
    for (int i = 0; i < n; ++i) {
        const JourPrevu &j = jours[i];
        const int cx = x0 + largeur * (2 * i + 1) / (2 * n);
        const bool aujourdhui = numero_du_jour_prevu(j) == numero_aujourdhui;
        char nom[24];
        jour_court(i18n::langue_courante(), ecran::heure::jour_semaine_du_jour(j.date_s, fuseau()), nom, sizeof nom);
        if (nom[0] >= 'a' && nom[0] <= 'z') {
            nom[0] = static_cast<char>(nom[0] - 'a' + 'A');
        }
        char haut[24], bas[24];
        fmt_temp(haut, sizeof haut, j.max_dix);
        fmt_temp(bas, sizeof bas, j.min_dix);
        const std::uint32_t c_haut = connu(j.max_dix) ? couleur_temperature(j.max_dix, t.rampe) : t.texte_3;
        const std::uint32_t c_bas = connu(j.min_dix) ? couleur_temperature(j.min_dix, t.rampe) : t.texte_3;
        const std::uint32_t c_nom = aujourdhui ? t.accent : t.texte_2;
        const int cote = large ? px(48) : px(40);
        if (large) {
            // Une seule rangée : le nom, l'icône, « 14° / 8° ».
            const int w_nom = dz::largeur_texte(g.petit, nom);
            const int w_haut = dz::largeur_texte(g.corps, haut);
            const int w_bas = dz::largeur_texte(g.mini, bas);
            const int sep = px(8);
            const int w_tout = w_nom + px(12) + cote + px(12) + w_haut + sep + w_bas;
            int x = cx - w_tout / 2;
            const int milieu = c.y + c.h / 2;
            texte_base(c.pc, g.petit, nom, x, milieu + px(9), w_nom + px(4), LV_TEXT_ALIGN_LEFT, c_nom);
            x += w_nom + px(12);
            icones::meteo(c.pc.couche, icone_pour_code(j.code, true), cote, x, milieu - cote / 2, t);
            x += cote + px(12);
            texte_base(c.pc, g.corps, haut, x, milieu + px(11), w_haut + px(4), LV_TEXT_ALIGN_LEFT, c_haut);
            x += w_haut + sep;
            texte_base(c.pc, g.mini, bas, x, milieu + px(8), w_bas + px(4), LV_TEXT_ALIGN_LEFT, c_bas);
        } else {
            // Colonne étroite (portrait) : le nom au-dessus, l'icône et la maximale dessous.
            dz::texte(c.pc, g.mini, nom, cx - pas / 2, c.y + px(6), pas, LV_TEXT_ALIGN_CENTER, c_nom);
            const int w_haut = dz::largeur_texte(g.corps, haut);
            const int w_tout = cote + px(6) + w_haut;
            int x = cx - w_tout / 2;
            const int milieu = c.y + c.h - px(6) - cote / 2;
            icones::meteo(c.pc.couche, icone_pour_code(j.code, true), cote, x, milieu - cote / 2, t);
            x += cote + px(6);
            texte_base(c.pc, g.corps, haut, x, milieu + px(11), w_haut + px(4), LV_TEXT_ALIGN_LEFT, c_haut);
        }
    }
}

} // namespace principal
} // namespace ecran
