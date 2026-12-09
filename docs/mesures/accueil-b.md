# Accueil B, « la colonne de gauche » — ce qui est constaté sur le PC et à la compilation, ce qui reste à voir sur une carte

> **Summary (EN)** — The home screen B of [ADR-0032](../decisions/0032-accueil-b-la-colonne-de-gauche.md) (a « now » card, four tiles,
> a sun card, the frieze of the hours with the rain of the hour, the frieze of seven days) was **seen on PC renders at four sizes and
> compiled only**. The numbers below come from tool outputs of this session: core tests, targeted mutations, PC renders looked at one
> by one, a pixel identity check between the baked shapes and the same shapes drawn live, the memory endurance replay, the drawing
> cost on the PC bench before and after, and the ESP-IDF builds of both boards. **Nothing was flashed**: legibility on the panels,
> drawing and baking time on the ESP32-P4, memory on a board and a real rainy hour are **not verified**.

**Vu sur** : PC d'Axel (Windows 11) ; clang++ 23.1.5 avec AddressSanitizer + UBSan (tests), clang-format 23.1.5 ; LVGL 9.5.0 (rendu PC) ;
ESP-IDF 5.5.5 (compilation) ; branche `claude/accueil-b-4244b1` au-dessus de `origin/main` = `18fdc62` (ciel clair compris), commits `c2c73a0` et `f566a0b`, le 09/12/2026. **Aucune carte**
(ni Tab5 ni 7B), **rien flashé**, aucun port série ouvert.

Règle de lecture : « mesuré » = relu sur une sortie d'outil de cette session ; tout le reste est une lecture de code ou **non vérifié**.

## 1. Question

L'esquisse B (validée par Axel le 09/12/2026) tient-elle aux quatre tailles (1024 × 600 de la 7B, 1280 × 720 du Tab5, portraits 720 × 1280
et 600 × 1024) avec ses tailles de texte, sans rien inventer quand une donnée manque, et sans coûter plus cher à dessiner que l'accueil
d'avant ?

## 2. Constaté

| Quoi | Résultat | Comment |
|---|---|---|
| Tests du noyau, nouveaux | `test_accueil_b.cpp` **7 tests**, `test_accueil_frises.cpp` **17 tests**, évalués à la compilation (`constexpr`) **et** à l'exécution ; `test_accueil.cpp` : `theme_grise` vérifié aussi sur les rôles des frises | `python test/host/lancer.py --seulement test_accueil_b,test_accueil_frises,test_accueil` |
| Tests du noyau, tous | **2 138 tests exécutés avec AddressSanitizer + UBSan, tous verts** (crochet du commit `f566a0b`, mode « complet ») | `python test/host/lancer.py`, mode « complet (compilé + exécuté) » |
| Mutations ciblées | **306 sur 306 détectées, 0 problème** sur neuf fichiers : les huit `test_accueil*` (le filtre en prend le préfixe) et `test_visuel_icones` ; dont les **30 de ce travail** : 9 de la mise en page (`mutations_accueil_b.py`), 20 des frises (`mutations_accueil_frises.py`, dont 4 du ciel clair et du sommet de la lumière) et 1 du grisé des rôles des frises (`mutations_accueil.py`) ; chacune par le test prévu. Les 23 mutations de la carte pluie sont retirées avec son code (18 tests) | `python test/host/lancer.py --mutations --seulement test_accueil_frises,test_accueil_b,test_accueil,test_visuel_icones` |
| Rendus regardés | les variantes `refonte` (données de l'esquisse, recopiées de `donnees.js`) et `refonte-sans-previsions` aux **quatre tailles**, en français, à l'instant de l'esquisse (09/12/2026 10 h 40 à Paris) ; les autres variantes de la scène `principal` (soleil, pluie, neige, orage, nuit, périmée, pires cas en allemand et en turc…) ; le contrôle de place du banc : **0 texte qui ne tient pas** (un nom de ville et un libellé abrégés par « … » dans les pires cas allemands) | `.\tools\rendre.ps1 -Scene principal -Langue fr -Variante refonte,refonte-sans-previsions -Instant 2026-12-09T09:40:00Z` |
| Formes cuites = formes en direct | **384 images sur 384 identiques à l'octet** (scènes `principal`, `principal_themes` et `auto`, toutes leurs variantes, quatre tailles, code final `3c47f14`) entre le rendu normal (formes cuites dans l'image du fond) et `BANC_VERRE_DIFFERE=1` (formes dessinées en direct à la fin du dessin du fond) | comparaison des PNG, octet par octet |
| Deuxième rangée des pastilles | `test_accueil_b` : **20 tests** (la mise en page à 0, 1 et 2 rangées, le rangement : passer à la ligne plutôt que couper, la forme courte, qui descend, le pire cas mesuré en français, allemand, italien et en portrait) ; **40 mutations sur 40 détectées** (`--mutations --seulement test_accueil_b`, dont 9 pour la deuxième rangée). Rendus avant (`343a3e3`) et après, scènes `principal` et `auto` entières (français, quatre tailles) : **181 images sur 208 identiques au pixel** ; les 27 qui changent sont exactement celles dont une pastille était coupée avant (mode, normale, « Auto · alerte o… ») et, après, plus aucune pastille n'y est coupée sauf dans le pire cas en paysage ; en paysage seule la colonne de gauche change. Formes cuites et formes en direct (`BANC_VERRE_DIFFERE=1`) : 8 images sur 8 identiques à l'octet (pire cas, français et allemand, quatre tailles). Compilation Tab5 : 0 avertissement, `meridien.bin` 2 718 848 o (+2 640 o) | `python test/host/lancer.py --mutations --seulement test_accueil_b` ; PNG comparés au pixel |
| Toucher de la frise → page « 72 heures » | Scène `toucher_heures` (vrai pointeur LVGL, `main/ui_ciel72_ouvrir.cpp` compilé tel quel), 1280 × 720 et 1024 × 600, français : **aucun ECHEC** ; un appui sur la tuile du vent et un glissé sur la frise n'ouvrent rien ; un appui court ouvre la page une fois avec le pointeur des prévisions de l'écran ; « ‹ Accueil » ramène l'accueil et supprime la page, deux fois de suite ; l'accueil revenu est **identique au pixel** à l'accueil jamais touché. Deux mutations à la main (toucher non branché ; glissé non filtré dans `ui_principal_toucher.cpp`) : **2 sur 2 détectées** | `.\tools\rendre.ps1 -Scene toucher_heures -Langue fr -Instant 2026-12-09T09:40:00Z` ; PNG comparés au pixel |
| Mémoire en endurance | **OK** en 1280 × 720 et 1024 × 600 : une journée simulée minute par minute, rejouée trois fois, la troisième tient exactement la mémoire de LVGL de la deuxième (+0 o, +0 bloc) ; le témoin (fuite injectée de 108 o/min) est bien détecté. La scène d'endurance n'a pas de prévisions riches : elle passe par le repli sur la météo de l'accueil | `python tools/rendu/endurance.py` |
| Coût du dessin au banc (PC) | **Repeint complet plus rapide dans les 8 cas** (soleil et pluie, quatre tailles) : meilleure passe −8 à −18 % (par exemple 1 457 → 1 269 µs pluie 1024 × 600, 1 852 → 1 698 µs soleil 1280 × 720), 1 à 26 % de mélanges en moins (5 797 → 4 573 soleil 1024 × 600). **Construction de l'écran plus lente** : +1 à +2,6 ms (+34 à +85 %, soleil 1024 × 600 stable), par exemple 3 709 → 4 973 µs soleil 1280 × 720. Mesure alternée : `main` (`18fdc62`, worktree temporaire) et cette branche, trois passes chacun après une passe de chauffe, médiane de 15 repeints par passe ; les médianes varient jusqu'à ±30 % d'une passe à l'autre (PC partagé), d'où la meilleure passe. Sur l'ESP32-P4 : **non mesuré** | `$env:BANC_CHRONO = "1"` puis `.\tools\rendre.ps1 -Scene principal -Langue fr -Variante soleil,pluie -Taille 1024x600,1280x720,720x1280,600x1024` dans chaque arbre |
| Compilation Tab5 | **compile et lie, 0 avertissement** (commit `3c47f14`, ESP-IDF 5.5.5, 102 s) : `meridien.bin` **2 716 208 o** contre 2 637 808 o pour `main` (`18fdc62`, même machine) : **+78 400 o** ; DIRAM 137 210 o contre 136 938 (+272 o) ; 35 % de l'emplacement de 4 Mo libre. Jamais flashé | `.\tools\idf.ps1 "-DBOARD=tab5" set-target esp32p4` puis `build` et `size` |
| Compilation 7B | **compile et lie, 0 avertissement** (110 s) : **2 699 328 o** contre 2 620 976 o (**+78 352 o**) ; DIRAM 147 594 o contre 147 386 (+208 o) ; 36 % libre. Jamais flashé | même commande avec `waveshare-7b` |

## 3. Ce que les rendus montrent

Captures : `docs/captures/ecran/principal-refonte-*.png` et `principal-refonte-sans-previsions-*.png` (quatre tailles) ; les quatre
captures `principal-*-1280x720.png` déjà suivies sont refaites ; s'y ajoutent `principal-refonte-pastilles-1024x600.png`,
`principal-refonte-pastilles-pires-1024x600.png` (français) et `-de-1024x600.png` (allemand), `auto-refonte-alerte-orange-1024x600.png`
et `auto-refonte-alerte-rouge-720x1280.png`. Les autres captures `auto-*` (mode automatique) **ne sont pas refaites** : elles montrent
encore l'accueil d'avant, à refaire ou à retirer quand l'accueil B sera validé sur une carte.

| État | Ce qui s'affiche |
|---|---|
| Données de l'esquisse | « Il pleut · modérée », neuf bâtonnets de 5 min puis le sec, « fin vers 11 h 25 » ; dix heures (onze sur le Tab5) avec nuages, lumière, pluie, vent ; sept jours avec cumul et vent ; « Vent » en pastille d'alerte ; « Auto · Météo » dans la rangée des pastilles |
| Sans prévisions | les frises se remplissent de la météo de l'accueil, qui n'a ni nuages par étage, ni rayonnement, ni vent par heure : pas de traits de nuages, de ligne de lumière, de vent des heures, d'heures de soleil ni de pluie heure par heure des jours, la tuile des nuages dit « — » ; la colonne de la pluie lit les quarts d'heure (trois bâtonnets, « fin vers 11 h 15 ») |
| Météo périmée | tout est grisé, rôles des frises compris ; « Données périmées » dans la rangée des pastilles (la forme longue « Données de 07:52 · périmées » ne tient pas à côté de « Auto · Météo » en 1024 × 600) ; la colonne de la pluie dit « Pluie — » |
| Pastilles, cas courant (`refonte-pastilles`) | « Auto · Météo » et « +1,0° sur la normale » tiennent aux quatre tailles |
| Pastilles, pire cas (`refonte-pastilles-pires` : mode en pause, record de chaleur, « Exemple », données de 09:47 périmées) | **deux rangées** aux quatre tailles (choix d'Axel du 09/12/2026). Paysage : en haut « Auto · Météo », « Auto en pause » et « Exemple », dessous « Record de chaleur battu » et « Données périmées » ; la carte du soleil passe à 130 unités et garde toutes ses étiquettes ; rien ne sort de la carte ni ne touche les tuiles. **Il reste du texte coupé en paysage** (contrôle de place du banc, 7 textes) : « Auto · Mét… » et « Record de chal… » en 1024 × 600 (« Auto · Mé… », « Record de cha… » en 1280 × 720), « Hitzerekord gebroc… » en allemand (et « Auto · Wett… » en 1280 × 720). Portrait : la deuxième rangée sous le lieu, tout tient, forme longue « Données de 09:47 · périmées ». Avant ce changement : 24 textes coupés (« A… », « R… », « D… ») et « Exemple » hors de la carte en 1024 × 600 |
| Alerte orange, alerte rouge et deux autres (`auto`, `refonte-alerte-*`) | la grande carte d'alerte (triangle, « Alerte orange », titre, 14–22 h, « +2 ») à la place des quatre tuiles ; la carte du soleil, la colonne de la pluie et les deux frises restent ; « Auto · alerte orange » dans la rangée. Rendu identique au pixel avant et après le retrait du code de la carte pluie |
| Pires cas (allemand) | « Villeneuve-d'Ascq-L… », « Gewitter / mit starke… » sur deux lignes, « Böen 139 » sans la direction (la boussole la montre) |

## 4. Écarts voulus à l'esquisse (rien n'est inventé)

La lune est la phase calculée pour la date ; le libellé vient du code du temps ; la tuile humidité ne dit pas « humide » ; le vent des
jours n'est pas coloré par les rafales (le contrat n'a pas de rafales par jour) ; la pluie d'une heure est un bâtonnet (l'esquisse en
dessinait quatre) ; le texte d'une alerte est le titre de Vigie ; le « fondu » de l'esquisse est omis.

## 5. Non constaté

- **Tout ce qui se joue sur une carte** : lisibilité à un mètre des textes de 13 à 15 unités (environ 13 à 15 px sur la 7B), couleurs
  réelles, durée de la cuisson du fond et du repeint sur l'ESP32-P4, PSRAM des formes et RAM interne libre en marche, toucher et roue sur
  le nouvel accueil, une vraie heure de pluie.
- **Les prévisions riches sur l'appareil** : le client qui remplit `entrees.previsions` n'est pas dans ce changement ; sur une carte,
  l'accueil B lit donc pour l'instant la météo de l'accueil (variante « sans prévisions »).
- Les **cinq langues écrites par l'IA** (allemand, néerlandais, espagnol, italien, turc) : jamais relues par un locuteur.
- Le **code de la carte pluie** (ADR-0015 règle 2) et de la tuile de pluie est retiré (commit à part) ; le reste de l'ancien accueil
  (bande de pluie, bande des jours d'alerte, colonnes d'avant) ne l'est pas : il n'est plus atteint par ces trois thèmes.
- La **page « 72 heures »** est branchée sur l'appui court de la frise des heures et vérifiée au banc du PC seulement (scène
  `toucher_heures`, voir plus bas) : le vrai doigt sur une carte n'a pas été essayé. Sur l'appareil, tant que le client des prévisions
  riches n'est pas branché, la page s'ouvre sur « Météo indisponible ».

## 6. Pour refaire

```powershell
. .\tools\trouver_outils.ps1; . "$(Trouver-Outils)\env_hote.ps1" -Sanitizers
python test/host/lancer.py --seulement test_accueil_b,test_accueil_frises,test_accueil,test_visuel_icones --mutations
.\tools\rendre.ps1 -Scene principal -Langue fr -Variante refonte,refonte-sans-previsions,refonte-pastilles,refonte-pastilles-pires -Instant 2026-12-09T09:40:00Z
.\tools\rendre.ps1 -Scene principal -Langue de -Variante refonte-pastilles-pires -Instant 2026-12-09T09:40:00Z
.\tools\rendre.ps1 -Scene auto -Langue fr -Variante refonte-alerte-orange,refonte-alerte-rouge -Instant 2026-12-09T09:40:00Z
.\tools\rendre.ps1 -Scene toucher_heures -Langue fr -Instant 2026-12-09T09:40:00Z
python tools/rendu/endurance.py
.\tools\idf.ps1 "-DBOARD=tab5" set-target esp32p4
.\tools\idf.ps1 build
```
