# ADR-0038 — La fenêtre d'un jour : toucher une colonne de la frise des jours

> **English summary.** A short tap on a **column** of the days frieze of home screen B opens **that day** in a window (the F1 sketch
> chosen by Axel on 10/12/2026) instead of the "14 jours" page; long press (the wheel) and drag (ADR-0035) keep their roles. The window
> is a separate LVGL screen: a card on a dark margin, with the day and its date (« Aujourd'hui · Jeudi 10 décembre »), the place,
> « Les 14 jours › » (which opens the ADR-0034 page) and a close cross; a tap outside the card closes it too. The day is drawn from 0 to
> 24 h on the sky of the "72 heures" page (same dithered sky code), with sunrise and sunset written, rain on the horizon in the
> **source's own steps**, the temperature every 3 hours, sunshine as a golden area with the clear-sky potential dotted, wind every
> 3 hours and four tiles (rain, wind, sun, min · max). Today's past is dimmed. **Grain honesty**: a day the source only knows in 3- or
> 6-hour steps is never drawn as hourly, and the window says so. What falls under the cloud (drops, drizzle, flakes, hail, fog dashes,
> lightning) is drawn with the common brick of ADR-0037 (added on 11/12/2026): one sign per source step, from the weather code of the
> hour and the rain of the step; AROME-PI's quarter hours replace the hour where they exist (France, the next 5 to 6 hours); the
> lightning once per step; a **day's** code (Vigie without `code_hourly`, beyond 72 h) is never read. Same rules as the friezes of home
> screen B (ADR-0039): a day has the same signs in its column and in its window. The composition of the day is in the pure core (`ecran/visuel_jour.hpp`, tested on real Vigie
> answers). Status: **proposed**; seen on PC renders only, not on a board.

- **Statut** : **proposée**, écrite le 10/12/2026 d'après l'esquisse F1 retenue par Axel le même jour (`brouillons/meridien-refonte/ciel-frises`,
  `fenetreJour(…, 'F1')`, dépôt 00ProjetTab, hors de ce dépôt).
- *Note du 11/12/2026* : le disque du soleil et la lumière dessinée à part en bas sont remplacés par la lumière prévue dans
  l'arc du soleil ([ADR-0040](0040-la-lumiere-dans-l-arc-du-soleil.md)).
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1`, LVGL 9.5.0) le 10/12/2026, 1024x600 et 1280x720, en français, anglais, allemand et
  turc, sur les vraies réponses de Vigie de `test/host/donnees/` (Lorient reçue le 10/12/2026 à 12:29 UTC, Strasbourg et Fort-de-France
  le 09/12/2026 vers 16:41 UTC) : scène `jour` (aujourd'hui, samedi 12, vendredi 18 à Lorient ; samedi 12 à Strasbourg et à
  Fort-de-France ; « Les 14 jours › » ; la croix et la marge), scène `vigie_point` (la fenêtre ouverte par un vrai doigt au milieu de la
  frise des jours, cinq lieux), scène `toucher_heures` (allers-retours : l'accueil revenu est identique au pixel près). Les 66 variantes que
  `toucher_heures` et `vigie_point` rendaient déjà sur `main` `354bad5` (fr, deux tailles) sont identiques au pixel, sauf
  `jours-ouverte`, qui montre désormais la fenêtre ; la page 14 jours atteinte par « Les 14 jours › » est celle d'avant. **Aucune carte** :
  le toucher sur la vraie 7B reste à essayer après un flash demandé par Axel.
- **Vu sur** (ce qui tombe sous le nuage, 11/12/2026) : rendus du banc PC, scène `jour`, fr, 1024x600 et 1280x720 : Strasbourg aujourd'hui
  (mercredi 9, pluie et bruine d'AROME-PI au quart d'heure de 17 h 30 à 23 h), Strasbourg samedi 19 et Lorient vendredi 18 (par 6 h,
  la pluie de chaque pas, le code du jour non lu), Lorient samedi 12 (bruine des heures de 0 h, 1 h et 20 h) ; et, en rendu
  local, une vraie réponse de Lorient avec `code_hourly` (point « Ce qui reste »). **Aucune carte.**

## Contexte

Un appui court sur la frise des jours de l'accueil B ouvrait la page « 14 jours » (ADR-0034), quelle que soit la colonne touchée. Axel
voulait voir **un jour** en détail, sans quitter le fil des jours : l'heure de la pluie, le soleil, le vent, le plus froid et le plus
chaud. Parmi les esquisses de la planche « ciel-frises », il a retenu F1 : une carte posée sur l'accueil, le jour dessiné de minuit à
minuit sur le ciel de la page « 72 heures ».

Deux difficultés propres aux jours lointains :

- **Le grain de la source** : Vigie donne la pluie heure par heure sur 72 heures, puis par pas de 3 heures, puis de 6 heures (capture de
  Lorient du 10/12/2026 : des paliers alignés sur les multiples de 3 h et de 6 h UTC ; la température, les nuages et la lumière sont
  interpolés heure par heure). Dessiner ces paliers comme des heures ferait croire à une précision qui n'existe pas.
- **Les heures de `Previsions::heures`** (vent, rafales, direction, code) ne couvrent que 72 heures ; au-delà, seules les séries de
  336 heures (pluie, nuages, lumière, température) existent.

## Décision

1. **Le toucher** (`main/ui_principal_toucher.cpp`) : un appui court sur une colonne de la frise des jours appelle
   `ui_principal_sur_toucher_jours(rappel(previsions, jour))`, `jour` étant l'indice dans `Previsions::jours` du jour de la colonne (les jours
   déjà finis sautés, comme les colonnes de la frise : `jour::indice_de_colonne`). La colonne est trouvée sur la bande glissée de l'ADR-0035
   (`glisse::bord`, décalage de la frise compris). Depuis la fusion des frises B (ADR-0039, le 10/12/2026), la colonne vient de
   `ui_principal_jour_sous(x, y)`, à côté de la géométrie de la frise (cinq jours visibles, glissé compris). L'appui
   long (la roue) et le glissé ne changent pas ; un doigt qui a glissé n'ouvre rien. Sans prévisions riches, la page « 14 jours » s'ouvre
   à la place et dit « Météo indisponible ».
2. **Un écran à part** (`main/ui_jour_ouvrir.cpp`, même forme que les colles des pages) : la carte de l'esquisse (28..996 x 20..580 sur
   1024 x 600, mise à l'échelle sur le Tab5) sur une marge opaque sombre (le rôle `sol` de la palette du ciel). **Pas de voile
   translucide** sur l'accueil : celui de la roue a été retiré le 09/11/2026 parce qu'il mettait trop de temps à s'afficher. La croix ou
   un toucher dans la marge recharge l'écran d'avant ; « Les 14 jours › » ferme la fenêtre et ouvre la page de l'ADR-0034, dont
   « ‹ Accueil » ramène à l'accueil. Transitions instantanées. Le jour est retenu par **sa date** (son minuit local) : une nouvelle réponse
   le retrouve même si les jours ont glissé ; s'il n'y est plus, la fenêtre se ferme, jamais un autre jour à sa place.
3. **La composition est dans le noyau pur** (`components/core/include/ecran/visuel_jour.hpp`, testée par `test/host/test_visuel_jour.cpp`
   sur les vraies réponses de Lorient, Strasbourg et Fort-de-France, mutations dans `test/host/mutations_visuel_jour.py`) :
   - le jour de son minuit local au suivant (23 ou 25 heures au changement d'heure) ; chaque heure prend `Previsions::heures` quand elle y
     est, puis les séries (pluie, nuages, lumière, température) par-dessus ; le point de minuit suivant ferme la courbe ;
   - **le grain de chaque heure** : 1, 3 ou 6 heures selon son rang dans la série (`visuel::grain_source_h` du lot des données,
     ADR-0037 ; la règle provisoire `jour::grain_source_h` de la première version est retirée depuis le 11/12/2026 : une seule source),
     0 pour une heure inconnue ;
   - **la pluie par blocs** : une heure au grain horaire, sinon un bloc par pas de la source, aligné sur ses multiples UTC, coupé à une heure
     inconnue ; la valeur d'un bloc est la moyenne de ses heures ;
   - les tuiles : la pluie (le cumul du jour de Vigie, et « N h de pluie », « connue par N h », « pas de pluie », « moins de 0,5 mm » ou
     « cumul du jour » : jamais « 0 h de pluie » sous un cumul que la série ne montre pas) ; le vent (le plus fort, ses rafales et son heure
     quand toutes les heures du jour sont connues, sinon le maximum du jour, « vent le plus fort ») ; le soleil (les heures de soleil et
     l'UV du jour de Vigie) ; « min · max » (avec leurs heures quand toutes les heures sont connues) ;
   - les échelles : la température sur au moins 5 °C ; la lumière jusqu'au plus haut de ce qu'un ciel clair donnerait ce jour-là au lieu
     (`visuel::ciel_clair_wm2`, au moins 320 W/m²), pour comparer un jour d'été et un jour d'hiver ;
   - l'estompe du passé d'aujourd'hui, mêlée au tampon du ciel (`jour::estomper_rgb565`) : un rectangle posé par-dessus aurait assombri
     les coins arrondis de la carte.
4. **Le grain est dit** en haut à gauche du ciel : « prévision heure par heure » ; « prévision par 6 h (la source ne donne pas plus fin) » ;
   « prévision heure par heure jusqu'à 17h, puis par 3 h » le jour où il change ; « pas de détail heure par heure » sans aucune heure. En
   jaune (rôle `avertissement`) dès que le jour n'est pas connu heure par heure d'un bout à l'autre.
5. **Rien n'est recopié** : le ciel est celui de la page « 72 heures » (`ciel72::composer` sur les heures du jour, `ciel72::dessiner` de
   `visuel_ciel72_trame.hpp` dans un tampon RGB565), les échelles de la pluie et de la lumière celles de `visuel_frises.hpp`, la courbe,
   la flèche de vent et le petit soleil ceux des frises (`ui_frises.h`), les primitives celles de `ui_meteo_dessin.h`. Couleurs : les rôles
   du thème du ciel (`kThemeCiel`) et de la palette du ciel (`ciel72::kPalette`). Textes : 17 clés nouvelles dans les sept langues
   (section « la fenêtre d'un jour » de `i18n/*.yaml`), les autres reprises (« Aujourd'hui », « sec », « raf. %d », les étages de nuages).
6. **La mémoire** : l'état de la fenêtre (le jour composé, la `Previsions` de travail du composeur, la courbe) est alloué par `lv_malloc`
   (PSRAM) le temps de l'ouverture ; le tampon du ciel aussi (`lv_draw_buf_create`, RGB565 : 932 x 398 pixels, environ 742 Ko, sur la
   7B ; environ 1,16 Mo sur le Tab5), rendu à la fermeture. Rien de gros sur la pile de la tâche LVGL : quatre chemins de plus gardés par
   `tools/pile_statique.py` (le toucher qui ouvre la fenêtre, « Les 14 jours › », ses dessins, son minuteur). La première compilation
   les faisait **déborder** de 1 056 o (ouverture) et 832 o (minuteur) : `j.ciel = Ciel{}` dans le noyau et `E.jour = Jour{}` dans la
   fenêtre posaient chacun un temporaire d'environ 2 Ko sur la pile ; ils sont remis à zéro champ par champ (testé :
   `sans_previsions_sans_fuseau_ou_hors_des_jours_rien_n_est_compose`).
7. **Ce qui tombe sous le nuage** (ajouté le 11/12/2026, après la fusion du lot des données) : gouttes, bruine, flocons, grêle, brouillard
   et éclair, **avec la brique commune** de l'ADR-0037 (`sous_nuage::classer` pour les règles, `sous_nuage_ui::dessiner` pour les formes
   et les couleurs du thème), jamais d'autres règles. Le noyau (`jour::composer`) donne :
   - **un signe par pas de la source** (`Bloc::signe`) : le type de temps de la première heure du pas (le code de `hourly`, puis
     `serie_code` : `code_hourly`, ou le repli de Vigie dans ses 72 premières heures) et la pluie moyenne du pas. Au grain de 3 ou
     6 heures, un seul signe pour le pas entier, jamais heure par heure. Le code de l'heure se lit par **`sous_nuage::code_heure`**
     (`visuel_sous_nuage.hpp`, testée par `test_visuel_sous_nuage.cpp`) : la seule lecture, partagée avec les frises B (ADR-0039) ;
   - **le code d'un jour n'est jamais lu** (`serie_code_source` = `HeuresPuisJour`, au-delà de `serie_code_horaire_nb` : une Vigie sans
     `code_hourly`) : il ne dit pas ce qui tombe à une heure donnée (ADR-0037) ; la pluie du pas se dessine seule (des gouttes à son
     intensité, rien sur un pas sec). Une première version en tirait le genre (de la neige sous chaque pas mouillé d'un jour « averses de
     neige ») : retirée avant la fusion pour que la fenêtre et la frise des jours (ADR-0039) disent la même chose d'un même jour ;
   - **les quarts d'heure d'AROME-PI** (France, les 5 à 6 prochaines heures, `sous_nuage::creneau_de_quart` avec le code de l'heure qui les
     contient) remplacent l'heure là où ils existent : une tranche par quart d'heure (« aucun » veut dire rien, même si l'heure dit
     pluie) ; un quart dont ni la pluie ni le genre ne sont connus garde le signe du pas (jamais un trou inventé dans une pluie connue) ;
     la part d'un pas que les quarts ne couvrent pas garde le signe du pas (`Jour::tranches`, dans l'ordre du temps) ;
   - **l'éclair une fois par pas** (le code de l'heure le dit ; AROME-PI ne dit pas l'orage) : jamais quatre par heure.

   Le dessin suit l'esquisse F1 : la pluie, la neige et la grêle entre la nappe basse et les barres de pluie (`y_haut + 132` à
   `y_hor - 26`, symboles à 1,25 fois la taille des esquisses), le brouillard posé sur l'horizon (26 de haut), l'éclair au milieu de la
   zone des symboles. La graine du semis est l'instant de la tranche : une tranche se repeint à l'identique. Les barres de pluie ne
   changent pas (la série, par pas de la source) : sous un quart d'heure « aucun », la barre de l'heure reste.

## Mesures (Waveshare 7B, compilation seulement)

*Vu sur* : PC de l'auteur, ESP-IDF 5.5.5, `BOARD=waveshare-7b`, le 10/12/2026 ; « avant » = `main` `354bad5` (worktree détaché), « après » =
cette branche avant son premier commit (version `-dirty`). Rien n'a été flashé.

| | avant | après | écart |
|---|---:|---:|---:|
| `meridien.bin` | 2 837 328 o | 2 874 944 o | +37 616 o |
| code en flash (`.text`) | 1 642 592 o | 1 675 488 o | +32 896 o |
| constantes (`.rodata`) | 1 077 524 o | 1 082 244 o | +4 720 o |
| RAM interne statique (`.bss` + `.data`) | 57 416 o | 57 448 o | +32 o |

Pile de la tâche LVGL (8 192 o, réserve 512 o), `tools/pile_statique.py` : le pire chemin reste « minuteurs » (5 776 o, marge 1 904 o,
inchangé). Nouveaux chemins : toucher vers la fenêtre 5 488 o (marge 2 192 o), son minuteur 5 264 o (marge 2 416 o), ses dessins
4 512 o (marge 3 168 o), « Les 14 jours › » 3 840 o (marge 3 840 o). « Toucher vers la page 72 heures » passe de 5 456 à 5 520 o : la trame
de `sur_toucher` passe de 48 à 112 o (le calcul du jour touché, mis en ligne par le compilateur). Ni la pile ni le temps d'ouverture n'ont été relevés sur la carte.

**Ce qui tombe sous le nuage (point 7)** : *Vu sur* : PC de l'auteur, ESP-IDF 5.5.5, `BOARD=waveshare-7b`, le 11/12/2026 ; « avant » =
`main` `9eb4b0f` (le lot des données fusionné), « après » = la branche `claude/fenetre-jour-donnees` (`2a9ebbf`), même dossier de
compilation. Rien n'a été flashé.

| | avant | après | écart |
|---|---:|---:|---:|
| `meridien.bin` | 2 934 672 o | 2 946 528 o | +11 856 o |
| code en flash (`.text`) | 1 726 432 o | 1 738 080 o | +11 648 o |
| constantes (`.rodata`) | 1 091 020 o | 1 091 236 o | +216 o |
| RAM interne statique (`.bss` + `.data`) | 57 464 o | 57 464 o | 0 |

Pile de la tâche LVGL : seuls les dessins de la fenêtre changent, de 4 512 à 4 528 o (marge 3 152 o) ; le pire chemin reste
« minuteurs » (5 776 o, marge 1 904 o) ; le toucher vers la fenêtre (5 520 o) et son minuteur (5 360 o) ne changent pas.

## Alternatives écartées

- **Un voile translucide sur l'accueil** (la carte posée sur la couche du haut) : c'est l'esquisse, mais le voile de la roue a été retiré
  pour sa lenteur ; la marge opaque garde la carte au même endroit.
- **Dessiner les heures lointaines heure par heure** (interpoler les paliers de 3 ou 6 heures) : plus joli, mais faux ; la fenêtre dit le
  grain et dessine les blocs.
- **Ouvrir la page « 72 heures » décalée sur le jour** : elle ne couvre que 72 heures et ne dit pas le grain.
- **Composer le jour dans le fichier de dessin** : intestable sur le PC ; le noyau pur se teste sur les vraies réponses.

## Ce qui reste, et ce qui la remettrait en cause

- Le lot des données (ADR-0037) est branché depuis le 11/12/2026 (point 7) ; la colonne touchée vient des frises B (point 1).
- `code_hourly` est servi par l'instance publique de Vigie depuis le 10/12/2026 au soir (vigie-api `7f75526`), mais
  aucune capture de `test/host/donnees/` ne l'a (elles sont plus anciennes) : les tests du noyau le vérifient sur des prévisions
  fabriquées (`le_code_d_un_jour_n_est_jamais_lu`), et une vraie réponse de Lorient qui le porte (reçue le
  10/12/2026 à 18:14 UTC, 335 heures, aucune nulle) n'a été vue qu'en rendu local, non versé au dépôt : samedi 12 heure par heure
  (bruine à 2 h, pluie à 3 h, bruine à 4 h et 8 h), lundi 14 par 3 h, mercredi 16 et samedi 19 par 6 h (bruine, bruine dense), chaque
  pas avec son propre code. Une recapture des réponses de test le versera aux tests (elle change tous les attendus de Lorient).
- Les barres de pluie restent celles de la série par pas de la source, même là où AROME-PI donne des quarts d'heure.
- Le regard d'Axel sur la 7B, et un vrai doigt sur la vraie dalle.
