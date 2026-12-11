# ADR-0037 — Les frises sans icônes : les données et la brique commune (lot 1 sur 3)

> **English summary.** Decision of the owner on 10/12/2026: the home screen friezes lose their weather icons. The sky is drawn like the
> "72 heures" page, and **what falls is drawn under the cloud**: drops, dots of drizzle, snowflakes, hail grains, rain and snow mixed,
> fog dashes, a lightning bolt. Home screen B gets a 6-hour window at quarter-hour grain where AROME-PI gives it (France), and five
> wider days in a continuous sky from midnight to midnight; touching a day opens a window (F1). This is done in **three lots**; this
> ADR is lot 1, **data and the shared drawing brick, with no change to what the home screen draws**. (1) The contract `Previsions`
> grows by 664 bytes (8 472 to 9 136): the 15-minute steps of AROME-PI (`short_term`), and a series of one weather code per hour over
> 14 days (`code_hourly` from Vigie when it exists, otherwise the code of each of the 72 hours, then the code of the day, flagged as
> such). (2) A pure classifier says what to draw under a cloud for a slot and where to put the symbols; it never draws a sign without
> data. (3) A drawing brick and a PC render scene. The honesty rule: a forecast given by 3 or 6 hours is not drawn as hourly, and the
> window of a far day says so. Status: **proposed**; PC renders only, built for the Waveshare 7B, not flashed.

- **Statut** : **proposée**, écrite le 10/12/2026 après les choix d'Axel du même jour sur les esquisses « frises sans icônes »
  (`brouillons/meridien-refonte/ciel-frises/` du dépôt 00ProjetTab, hors de ce dépôt) : accueil B (une fenêtre de 6 heures au quart
  d'heure là où AROME-PI le donne, cinq jours plus larges en ciel continu de minuit à minuit), fenêtre F1 au toucher d'un jour.
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1 -Scene sous_nuage`, LVGL 9.5.0, 1024x600) ; compilé pour la Waveshare 7B. **Pas flashé,
  pas essayé sur une carte** : ce lot ne change rien de ce que l'accueil dessine.
- **Côté Vigie** : `short_term` existe déjà dans `/v1/point` (France seulement, `null` ailleurs). `code_hourly` n'existe **pas encore** :
  il est écrit sur la branche `claude/point-code-hourly` de `Axellum/vigie-api` (commit `8647da5`), sans PR ni déploiement. Le firmware
  de ce lot fonctionne sans lui (repli ci-dessous) et le lit dès qu'il sera servi.

## Contexte

Les frises de l'accueil montraient une icône météo par heure et par jour. Les esquisses du 10/12/2026 les remplacent par le ciel dessiné
comme la page « 72 heures » (ADR-0033), avec **sous le nuage** ce qui tombe. Pour cela l'écran a besoin de ce que Vigie sait de plus fin
et que le contrat `Previsions` ne gardait pas : le type de temps heure par heure au-delà de 72 heures, et les quarts d'heure d'AROME-PI.

## Décision

1. **Le contrat** (`components/core/include/ecran/visuel_previsions.hpp`, ajouts seulement ; `static_assert(sizeof(Previsions) < 12 * 1024)`) :

   | Champ | Rôle | Octets |
   |---|---|---|
   | `serie_code[336]` (`uint8_t`) | le type de temps (code WMO 0 à 99) de chaque heure de 14 jours ; `CODE_INCONNU` (255) pour une heure que rien ne donne, jamais 0 (ciel clair) | 336 |
   | `serie_code_nb`, `serie_code_debut_s`, `serie_code_source`, `serie_code_horaire_nb` | combien d'heures portent un code, l'instant de la première, d'où vient la série (`CodeHourly`, `HeuresPuisJour`, `Aucune`), et jusqu'où le code est vraiment celui de l'heure | 24 |
   | `aromepi[24]` (`PasAromePi`, 12 o chacun : visibilité, pluie en centièmes de mm sur 15 min, rafales, grêle en dixièmes de kg/m², genre) | les pas de 15 minutes d'AROME-PI (6 h) | 288 |
   | `nb_aromepi`, `aromepi_debut_s`, `aromepi_pas_s` | combien, le début du premier pas (Vigie écrit la **fin** de chaque pas, le début est lu une fois en moins), le pas (900 s) | 16 |

   `sizeof(Previsions)` : **8 472 → 9 136 octets** (mesuré avec clang, 10/12/2026), sous la garde de 12 Ko. La fonction pure
   `grain_source_h(heures_depuis_le_debut)` rend 1, 3 ou 6 (heures) d'après `GRAIN_1H_JUSQU_A_H = 72` et `GRAIN_3H_JUSQU_A_H = 144`.
2. **Le lecteur** (`vigie_point.hpp`) lit `short_term` (pas contigus de 900 s sinon la section est refusée, 24 pas au plus, un champ nul
   reste inconnu) et `code_hourly` (début multiple d'une heure de la série sinon refusé, code de 0 à 99, une fin de tableau nulle ne
   compte pas). Une section refusée est dite par son diagnostic et ne garde rien. **Sans `code_hourly`**, repli : le code de chaque heure
   de `hourly` (72 h) puis, pour chaque heure d'un jour plus loin, **le code du jour** (`daily[].code`) ; `serie_code_source` le dit, et
   `serie_code_horaire_nb` n'inclut jamais une heure qui porte le code d'un jour. Si ni l'un ni l'autre ne donne de code, la série reste
   `CODE_INCONNU` : jamais 0. `nb_serie` et `serie_debut_s` ne changent pas (les autres consommateurs restent identiques) : la série des
   codes a sa propre ancre.
3. **Le classement** (`components/core/include/ecran/visuel_sous_nuage.hpp`, C++17, `constexpr`, sans LVGL ; testé par
   `test/host/test_visuel_sous_nuage.cpp`, mutations dans `test/host/mutations_visuel_sous_nuage.py`) : pour un créneau (code WMO,
   pluie en mm/h, genre AROME-PI, grêle, visibilité) rend le genre (rien, pluie, bruine, neige, pluie et neige, grêle), l'intensité 0 à 3,
   le brouillard (niveaux 1 et 2) et l'orage. Un orage **et** de la pluie ensemble sont possibles ; le brouillard peut être seul.
   - Priorité : le genre d'AROME-PI du quart d'heure d'abord (« aucun » veut dire rien, même si le code de l'heure dit pluie), puis le
     code WMO (51-57 bruine, 61-67 et 80-82 pluie, 71-77 et 85-86 neige, 45 et 48 brouillard, 95-99 orage dont 96 et 99 avec grêle),
     puis la quantité de pluie (au moins 0,1 mm/h).
   - Intensité : celle du code (faible, modérée, forte) ou, si elle est plus forte, celle de la quantité : trois tiers de l'échelle
     logarithmique du radar de l'écran (0,05 à 32 mm/h), soit 0,1 à 0,43, 0,43 à 3,7 et plus de 3,7 mm/h.
   - Seuils de vigie-api repris tels quels : grêle diagnostiquée à 8 kg/m² (petite) et 16 (forte), visibilité réduite sous 1 000 m et
     très réduite sous 200 m. La visibilité ne dit « brouillard » que si rien ne tombe (une forte pluie la réduit aussi).
   - **Honnêteté** : jamais de signe inventé. Code inconnu et pluie inconnue : rien. Un code que Vigie ne rend pas (la table WMO a des
     trous) : rien. Les éclairs de `storms.hours` de Vigie ne sont pas lus par l'appareil, donc l'orage ne vient que du code.
   - Le semis (`pour_chaque_symbole`) pose des rangées décalées d'une demi-case, la densité tirée sur une graine stable (la même colonne
     se repeint à l'identique) ; **chaque symbole reste entier dans sa zone**, et une zone trop petite pour un symbole n'en reçoit aucun.
4. **La brique de dessin** (`main/ui_sous_nuage.cpp`, `.h` : LVGL pur, sur `ui_meteo_dessin.h` et `dessin::Pinceau`) : la goutte (une
   pointe et un ventre), le point de bruine, le flocon à trois traits, le grain de grêle bordé, l'éclair (sept points, cinq triangles,
   cerné d'un pixel), les tirets du brouillard. **Aucune couleur en dur** : `sous_nuage::couleurs(theme)` tire tout des rôles du thème
   (pluie, neige, éclair, brume) ; la bruine est le mélange de la pluie et de la neige, le contour de l'éclair son jaune assombri, les
   tirets la brume éclaircie par le texte. Aucun rôle nouveau, donc aucun thème à compléter. La scène de rendu est
   `tools/rendu/scenes/scene_sous_nuage.cpp` (planches `docs/captures/ecran/sous_nuage-*.png`).
5. **Ce que ce lot ne fait pas** : aucune frise n'appelle la brique ; `accueil_frises.hpp`, `ui_frises.cpp` et l'accueil sont inchangés.
   Les lots suivants : (2) les frises B (fenêtre de 6 h au quart d'heure, cinq jours en ciel continu) ; (3) la fenêtre F1 d'un jour.

## Le grain réel des sources (mesuré le 10/12/2026)

Sur les captures de `test/host/donnees/` (Lorient, Strasbourg, Oslo ; Adélaïde est sèche donc non concluante ; Fort-de-France ne donne que
38 heures) :

- **Pluie** : horaire jusqu'à environ +72 h ; ensuite des plateaux de **3 h** jusqu'à environ +131 h (Lorient : demi-blocs de 3 h différents
  jusqu'à +126 h ; Strasbourg jusqu'à +128 h) ; ensuite des plateaux de **6 h** alignés sur 0, 6, 12 et 18 h UTC (premiers blocs de 6 h
  constants non nuls vers +134 h à Strasbourg et Oslo ; plateaux nets dès +144 h).
- **Nuages** : ils ne sont **pas** interpolés linéairement (la prémisse « linéarité de `sky_hourly` » est inexacte : un test à ±1 échoue
  sur toutes les captures) mais en courbe lisse ; le grain se lit à la troisième différence, qui tombe à 1-3 dès +132 à +144 h (rugueuse,
  7 à 22, de +72 à +126 h).
- **Lecture** : les pas du modèle mondial sont relatifs à son propre calcul, donc décalés de quelques heures par rapport à
  « maintenant » : le pas de 3 h se voit vers +78 à +84 h, celui de 6 h entre +132 et +144 h. Les constantes retenues sont celles de la
  règle des esquisses (72 h et 144 h) : **entre +132 et +144 h la source est un peu plus grossière que la règle ne le dit**. Hors France
  (Oslo), pas de grain clairement différent.
- **AROME-PI** (France) : 19 pas à Lorient, 22 à Strasbourg, 0 à Oslo et Adélaïde (`short_term` nul), soit 4 h 45 à 5 h 30 de quarts d'heure.

## Règle d'honnêteté pour les frises suivantes

Une prévision donnée par 3 ou 6 heures n'est **pas dessinée comme horaire** : au-delà de `grain_source_h`, les frises la dessinent à son
pas (barres de pluie larges, nappes lissées), et la fenêtre d'un jour lointain l'écrit (« prévision par 6 h »). Le type de temps (pluie,
neige, brouillard, orage) n'existe heure par heure que sur 72 heures ; après, il n'y a qu'**un code par jour** (`serie_code_source` =
`HeuresPuisJour`) tant que Vigie n'envoie pas `code_hourly`, et il ne se dessine pas comme un type de temps horaire.

## Alternatives écartées

- **Étendre `HeureFrise` à 336 heures** : 336 × 64 o = 21 Ko, au lieu de 336 o pour un octet par heure.
- **Un code `0` pour une heure sans code** : 0 est « ciel clair » ; une heure inconnue serait dessinée claire.
- **Lire les éclairs de `storms.hours`** : pas encore lus par `vigie_point.hpp` ; l'orage vient donc du code seul. À reprendre si on les lit.
- **Un nouveau rôle de thème par signe** : les rôles pluie, neige, éclair et brume suffisent, mélangés ; aucun des quatre thèmes n'est à
  compléter.

## Ce qui n'est pas fait ou pas vérifié

- **Rien n'est dessiné par l'accueil** ; aucun essai sur carte (ni flash). La compilation pour la 7B réussit et la garde de pile
  (`tools/pile_statique.py`) donne 5 776 o au pire pour la chaîne des minuteurs LVGL, comme avant (ADR-0036), marge 1 904 o.
- `code_hourly` n'est pas déployé : le chemin `CodeHourly` n'est testé que sur une réponse **fabriquée** (la capture de Lorient dans
  laquelle on glisse un `code_hourly` inventé) ; les captures n'ont pas le champ.
- Le flocon à la taille des esquisses (rayon de 3 px) se lit comme un petit « + » ; il devient une étoile à six branches à partir de
  1,5 fois cette taille (planche `sous_nuage-grand`).
- Les captures hors France n'ont pas de `short_term` : la lecture d'AROME-PI n'est vue que sur Lorient et Strasbourg.

## Ce qui la remettrait en cause

Un `code_hourly` de Vigie dont le grain réel diffère de celui mesuré ici (alors : `GRAIN_*_JUSQU_A_H`) ; une lecture de `short_term` qui
coûterait trop de mémoire à l'état de l'accueil (alors : moins de 24 pas).
