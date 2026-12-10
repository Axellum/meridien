# ADR-0034 — La page « 14 jours » : la frise des jours de l'accueil, sur quatorze colonnes

> **English summary.** A short tap on the days frieze of home screen B opens a new full-screen page, "14 jours": **fourteen day columns**
> across the page, drawn by **the same code as the seven-day frieze** of the home screen (`main/ui_frises.cpp`: golden glow on sunny days,
> today's frame, icon and cloud layers, max and min curves joined by a tinted band, the light curve and the hours of sun under it, rain
> bars, the day's total and the wind). The header is shared with the "72 heures" page's look ("‹ Accueil", the title, "place · time"). When
> the source gives fewer than fourteen days (seven on the Open-Meteo fallback), the page shows what it has and the title says "7 jours".
> A drag opens nothing; "‹ Accueil" brings back the home screen unchanged to the pixel. Nothing big goes on a task stack: the page state
> (about 90 kB, 685 shapes out of 1,600 on the real Vigie answers) is in PSRAM. Status: **proposed**; seen on PC renders (real Vigie
> answers for five places, 1280x720 and 1024x600) with a real LVGL pointer; the ESP-IDF build of both boards and the static stack guard are
> the only firmware checks; **never flashed, not seen on a board**.

- **Statut** : **proposée**, écrite le 09/12/2026. La page est prévue par le plan de la refonte (lot 3) et Axel a choisi le 09/12/2026
  « 14 jours = on garde l'actuel » : l'esquisse D2 (planche « voir plus »), quatorze colonnes de jours pleine page. Il avait essayé de
  toucher la frise des jours sur la 7B : rien ne s'ouvrait.
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1`) le 09/12/2026, LVGL 9.5.0, 1280x720 et 1024x600 : scène `toucher_heures`
  (variantes `jours-ouverte`, `jours-revenue`, sur les prévisions de l'esquisse) et scène `vigie_point` (variantes `<lieu>-14j`, sur les
  vraies réponses de Vigie du 09/12/2026 : Lorient, Strasbourg, Oslo, Adélaïde, Fort-de-France). Compilée pour la 7B et le Tab5
  (ESP-IDF 5.5.5) ; **jamais flashée, jamais vue sur une carte**.

## Contexte

L'accueil B (ADR-0032) a une frise de sept jours ; les prévisions riches (`ecran::visuel::Previsions`, ADR-0031) en donnent quatorze quand
Vigie répond, sept sur le repli d'Open-Meteo. La page « 72 heures » (ADR-0033) s'ouvre au toucher de la frise des heures ; celle des jours
n'ouvrait rien. L'esquisse D2 (`esquisses.js`, `friseJours(12, 52, 14, 1000/14, 538, …)`) est la frise des jours de l'accueil, étirée sur
toute la page et sur quatorze colonnes, avec l'en-tête de la page « 72 heures ».

## Décision

1. **Une page plein écran** sur un écran à part, comme « 72 heures » : `main/ui_jours14.cpp` (LVGL pur, rendu aussi sur le PC) et sa colle
   `main/ui_jours14_ouvrir.cpp` (lecture du lieu, de l'heure, du fuseau ; minuterie de 500 ms). Transitions instantanées. Deux objets :
   le fond, qui dessine tout dans un seul rappel `LV_EVENT_DRAW_MAIN`, et la zone cliquable de « ‹ Accueil ».
2. **Les colonnes sont celles de la frise de l'accueil, sans copie** : le noyau pur les compose (`frises::colonnes_jours`, jusqu'à
   `COLONNES_JOURS_MAX` = 14) et `main/ui_frises.cpp` les place et les dessine (`geometrie_jours`, `formes_jours`, `dessiner_jours`).
   Seules les mesures changent : `RANGS_JOURS_PAGE`, relevées sur l'esquisse D2 (noms à 24 unités, icônes à 58, courbes entre 160 et 320,
   ligne de lumière à 372 avec les heures de soleil dessous, pluie posée à 470, cumul et vent en bas), dans la boîte de l'esquisse
   (12 à 1012 en largeur, 52 à 590 en hauteur, en unités du dessin de 1024 x 600 étirées à l'écran).
3. **Ce que les deux écrans partagent est déplacé dans `ui_frises`** plutôt que copié : le voile entre les courbes des maximales et des
   minimales (`voile_entre`, cuit dans une image, venu de `ui_principal_voiles.cpp`) ; le nom des jours (« Auj. », « Jeu 10 » :
   `premier_est_aujourdhui`, `nommer_jours`, venus de `ui_principal_b.cpp`) ; l'en-tête des pages pleines (`dessiner_entete_page` : chevron,
   « Accueil », titre centré, « lieu · heure » à droite, « Données périmées » devant quand la météo est vieille). Le rendu de l'accueil est
   inchangé au pixel près (scène `toucher_heures` comparée à `main`). La page « 72 heures » garde pour l'instant sa propre copie de
   l'en-tête : une autre session la modifie en ce moment.
4. **Moins de quatorze jours** : la page montre ce que la source donne et le titre le dit (« 7 jours », clé « %d jours ») ; aucun jour n'est
   inventé. Sans prévisions, « Météo indisponible ». Des prévisions vieilles grisent la page comme l'accueil (`accueil::theme_grise`).
5. **Le toucher** : un appui court (`LV_EVENT_SHORT_CLICKED`) sur la frise des jours de l'accueil B ouvre la page
   (`ui_principal_sur_toucher_jours(ui_jours14_ouvrir)` dans `main/ecran_principal.cpp`) avec les prévisions que l'accueil affiche ; un doigt
   qui a glissé (`roue::a_glisse`) n'ouvre rien ; la frise des heures n'ouvre jamais cette page, ni celle des jours la page « 72 heures ».
   Vérifié au banc avec un vrai pointeur LVGL : un appui sur une tuile et un glissé sur la frise n'ouvrent rien, deux allers-retours
   rendent un accueil identique au pixel près.
   *Note du 10/12/2026* : depuis l'[ADR-0038](0038-fenetre-d-un-jour.md), un appui court sur une colonne de la frise des jours ouvre la
   **fenêtre de ce jour** (`ui_principal_sur_toucher_jours(ui_jour_ouvrir)`) ; cette page s'ouvre depuis son bouton « Les 14 jours › »,
   ou directement quand l'accueil n'a pas de prévisions riches (elle dit alors « Météo indisponible »).
6. **La pile** : rien de gros sur la pile d'une tâche. L'état de la page (colonnes, 1 600 formes au plus, noms, polices : 90 448 octets
   mesurés au banc sur PC) vient de `lv_malloc` (PSRAM d'abord) ; la composition est une fonction à part (`[[gnu::noinline]]`) pour que sa
   trame ne s'ajoute pas à celle du dessin. Les glyphes des grandes polices vont en PSRAM (`ressources::glyphes_en_psram`, partagée).
   Trois chemins sont ajoutés au garde statique (`tools/pile_statique.py`) : le toucher qui ouvre la page, ses dessins, sa minuterie.
7. **Les textes** : « 14 jours » et « %d jours » dans la table des sept langues (allemand, néerlandais, espagnol, italien et turc écrits
   par l'IA, pas relus par un locuteur natif).

## Alternatives écartées

- **Une page qui dessine ses propres colonnes** : une seconde copie de la frise des jours à tenir à jour ; tout ce que D2 demande, la frise
  de l'accueil le dessine déjà.
- **Des objets LVGL par colonne** : quatorze fois une dizaine d'objets pour une page qui ne bouge pas ; un seul objet qui dessine coûte moins.
- **Ouvrir sur un appui long ou par la roue** : l'accueil réserve l'appui long à la roue ; l'appui court sur une frise est déjà la règle de
  la page « 72 heures ».

## Ce qui n'est pas fait ou pas vérifié

- **L'image sur une dalle** et le temps d'ouverture sur le P4 : vus sur les rendus du banc seulement. Jamais flashée.
- **La marge de pile réelle** de la tâche LVGL quand la page s'ouvre : le garde statique la calcule ; le journal série de la carte ne l'a pas
  encore dite.
- **La mémoire sur la carte** : l'état (environ 90 ko) et l'image du voile viennent de `lv_malloc` ; non vérifié sur la carte.
- **Le vent en jaune pour les rafales fortes** de l'esquisse : la frise de l'accueil écrit le vent dans la couleur des textes secondaires,
  la page fait de même ; à changer dans la frise (les deux écrans d'un coup) si Axel le veut.
- **Le glissé des frises** (le reste du lot 3) : une autre PR.
- Trois copies de `glyphe_en_psram` restent dans Détails, Réglages et « 72 heures » ; la page « 72 heures » garde sa propre copie de
  l'en-tête. À remplacer par les versions partagées quand ces fichiers seront libres.

## Ce qui la remettrait en cause

Une ouverture trop lente sur la carte (alors : cuire les formes dans une image, comme l'accueil B) ; des colonnes trop étroites pour être lues
sur la 7B (alors : moins de jours à l'écran et un glissé) ; une source qui donnerait plus de quatorze jours.
