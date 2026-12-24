# ADR-0033 — La page « 72 heures » : un seul ciel dessiné pour trois jours

> **English summary.** A new full-screen page shows the next 72 hours as **one continuous drawn sky**, time running left to right.
> Behind the data: the real sunrise and sunset of each day (the sun's path is a **small, low parabola** between them, the same height every
> day: an image, not a measurement, continued at night by a shallow dashed trough under the horizon); the measured light compared with a clear sky at the place decides how bright the sun disc is; three cloud
> bands (high, middle, low) whose thickness follows the cover given by the weather source (a source that gives **only the total cover**, such as AROME
> Overseas, is drawn as **one** band on the middle row, labelled "clouds" and never "middle", see point 12); stars at night, dawn and dusk glow. The sky
> is **compact** and its day or night tint **runs down to the bottom of the page** behind the lower rows. On top: one rain bar per hour,
> standing on a **baseline at the bottom** (length = intensity on a logarithmic scale, colour = the radar scale), the temperature curve, a
> dotted light curve, and every three hours the wind (arrow and speed, gusts of 60 km/h or more in yellow) and the hour. A value the source does not
> give is **drawn as nothing** (no clear sky, no dry hour, no 0 km/h). The sky is rasterised **once** per series of forecasts into one
> RGB565 buffer in PSRAM (integer maths, 4 x 4 ordered dither) and laid down with one image draw; text, lines and bars are LVGL
> primitives in one `LV_EVENT_DRAW_MAIN` handler. The rules live in two tested pure-core files. A **short tap on the hours frieze** of
> the home screen B opens the page (`ui_ciel72_ouvrir()`, wired in `main/ecran_principal.cpp` on 2026-12-09; checked on the PC bench with
> a real LVGL pointer, scene `toucher_heures`). Status: **proposed**; seen on PC renders (9 variants, 2 sizes, 3 languages) and unit tests;
> **the ESP-IDF build, the raster time and the picture on a board are not checked**.

- **Statut** : **proposée**, écrite le 09/12/2026 à la demande d'Axel (« vas y code le ciel des 72 heures »), après qu'il a choisi l'esquisse
  « D1a · ciel continu » parmi trois (le « 14 jours » actuel est gardé tel quel).
- *Note du 11/12/2026* : le disque du soleil et la lumière dessinée à part en bas sont remplacés par la lumière prévue dans
  l'arc du soleil ([ADR-0040](0040-la-lumiere-dans-l-arc-du-soleil.md)).
- *Note du 23/12/2026* : le vent y prend la couleur de sa propre force ; la rafale de 60 km/h ne le teinte plus en jaune
  ([ADR-0050](0050-le-vent-sur-une-seule-echelle.md)).
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1`, scène `ciel72` : 9 variantes, 1280x720 et 1024x600, `fr en tr`), tests du noyau sur le
  PC ; **la compilation ESP-IDF, le temps du tracé du ciel et l'image sur une carte ne sont pas vérifiés** ; jamais flashée.

## Contexte

Le contrat des prévisions riches (`visuel_previsions.hpp`, `ecran::visuel::Previsions`, ADR de la PR #59) donne 72 heures de température, de
pluie, de nuages par étage (bas, moyens, hauts), de lumière, de vent et de rafales, avec « inconnu » pour ce que la source ne donne pas. Il
manquait une page qui les montre ensemble : l'accueil n'en garde que quelques heures, la page « 14 jours » donne des jours entiers. L'esquisse
retenue par Axel (« D1a · ciel continu 72 h », parmi trois essais) pose le temps en abscisse et dessine le ciel lui-même : on lit en un coup d'œil
« quand il fera beau, quand la pluie passe, d'où vient le vent ».

## Décision

1. **Une page plein écran**, sur un écran à part comme Détails et les réglages (`ui_ciel72.cpp`, LVGL pur, rendue aussi sur le PC ; colle
   `ui_ciel72_ouvrir.cpp`) : « ‹ Accueil » en haut à gauche, le titre, le lieu et l'heure à droite. Transitions instantanées, sans fondu.
2. **Le ciel est composé par le noyau pur** (`visuel_ciel72.hpp`, testé sur le PC) : pour chaque jour le lever et le coucher réels du soleil
   (module `soleil`, latitude et longitude du lieu) ; pour chaque heure la lumière du soleil, des nuages, de la pluie et de la température mis en
   forme (`HeureCiel`). **La courbe du soleil est une petite parabole** (`4 x (1 - x)`) entre le lever et le coucher, de même hauteur tous les
   jours (70 unités du dessin de 1024 x 600, au lieu de 165 avec la demi-sinusoïde de la première esquisse : Axel la trouvait trop haute) : c'est
   une image, pas une mesure (l'élévation réelle varierait peu sur trois jours et ne dirait rien de plus). **La nuit, la courbe continue sous
   l'horizon** : un creux peu profond (`creux_nuit_pm`, la même parabole retournée, 15 % de la hauteur du jour au milieu de la nuit), en
   pointillé bleu (`lueur_nuit`), comme la carte du soleil de l'accueil ; il dit combien le soleil descend dans la nuit. La nuit d'une fenêtre qui
   part ou finit de nuit emprunte le coucher d'hier et le lever de demain (`Ciel::soleil_avant`, `soleil_apres`) ; en nuit polaire le creux est au
   plus bas toute la journée.
3. **La luminosité du disque** vient de la lumière **mesurée** rapportée au ciel clair du lieu (formule de Haurwitz, `visuel::ciel_clair_wm2` et `part_ciel_clair_pm` de `visuel_frises.hpp`) : le disque est franc sous un
   ciel dégagé, pâle derrière des nuages épais. Sans lumière mesurée, la part de soleil vient des nuages ; sans nuages connus non plus, le disque reste à mi-chemin (ni franc ni pâle : on ne
   sait pas) et la courbe de lumière du bas n'est pas tracée.
4. **Les nuages** sont trois nappes (hauts, moyens, bas) dont la demi-épaisseur suit la couverture donnée par la source ; **une couverture
   inconnue ne dessine rien** (jamais un ciel clair inventé) et les noms des étages disparaissent avec elle. Une source qui ne donne que la
   couverture **totale**, sans étages, est dessinée autrement : point 12.
5. **La pluie** : une barre par heure de pluie, **posée sur une ligne de base en bas de la carte** (au-dessus de la rangée du vent, comme les frises
   de l'accueil, et non suspendue aux nuages bas comme dans la première version) qui monte avec l'intensité ; longueur et couleur sont celles de l'accueil (`visuel::hauteur_pluie_px` et
   `couleur_pluie`, `ThemePrincipal::radar`, `visuel_frises.hpp` : échelle logarithmique de 0,05 à 32 mm/h, palier du radar) ; une heure sans valeur n'a pas de barre ; le sommet de chaque épisode assez fort est écrit au-dessus de sa barre (« 9 mm/h »). Quand ce sommet est à la toute première ou à la toute dernière heure, sa colonne est collée au bord de la carte et le libellé en sortirait : il est **décalé vers l'intérieur, jamais rogné** (`cadrer_libelle` du noyau, testée et mutée ; le banc a deux variantes pour le voir, `pluie-debut` et `pluie-fin`).
6. **Le tracé** : le ciel (fond, étoiles, lueurs d'aube et de crépuscule, courbe et disque du soleil, nappes) est **un tampon RGB565 en PSRAM**,
   calculé une fois par série de prévisions (`visuel_ciel72_trame.hpp` : maths entières, tramage de Bayer 4 x 4, aucun flottant) et posé d'un
   coup par `lv_draw_image` avec ses coins du haut arrondis. Le tampon se **prolonge sous l'horizon** : la teinte jour ou nuit de chaque colonne
   continue derrière les rangées du bas (températures, lumière, pluie, vent) jusqu'en bas de la carte en s'estompant vers le sol (60/256 à l'horizon,
   31/256 en bas, couleur du sol tronquée comme l'écran RGB565 pour ne laisser aucun liseré) ; les rangées du ciel ne dépendent pas de ce prolongement. Il est recalculé seulement quand `version`, le fuseau ou le lieu changent ; le toucher
   et la minuterie de 500 ms ne font que redessiner le texte. Le reste (pluie, horizon, lever et coucher, températures, lumière, vent, heures) est
   dessiné par-dessus par les primitives de `ui_meteo_dessin.h` dans le seul rappel `LV_EVENT_DRAW_MAIN` d'un objet.
7. **L'échelle** : l'axe du temps s'étire sur la largeur de l'écran, les hauteurs suivent celle de l'écran, les formes rondes (disque, flèches,
   points) gardent leur forme (échelle du plus petit des deux rapports). Taille du tampon calculée, pas mesurée : 1250 x 658 x 2 = **1,6 Mo** sur
   le Tab5, 1000 x 548 x 2 = **1,1 Mo** sur la 7B (le ciel seul, 212 unités de haut, en prendrait 0,64 et 0,42 Mo ; `TRAME_H_MAX` = 768).
8. **Les formats d'heure sont ceux de l'écran** (« 12h », « 08:51 »), pas ceux de l'esquisse (« 12 h », « 8 h 47 ») : un seul format dans tout le firmware.
   Un nom de jour trop court pour tenir (une fenêtre qui part tard le soir) n'est pas écrit ; l'heure d'un lever ou d'un coucher passe de l'autre côté
   du point plutôt que de sortir de la carte.
9. **Une fenêtre plus courte que 72 heures** (24 heures sur les sources de repli, 35 en outre-mer ; le client météo ne l'invente pas) est
   dessinée telle quelle : l'axe du temps s'étire sur ce qu'on a, et le titre dit « 24 heures » (clé « %d heures ») plutôt que de mentir. Les
   nuages et la lumière que ces sources ne donnent pas restent inconnus : rien n'est dessiné pour eux.
10. **Les corrections d'Axel du 09/12/2026**, après avoir comparé le premier rendu à l'esquisse D1a : le soleil monte trop haut (une petite parabole
   à la place, point 2) ; la descente de nuit doit montrer jusqu'où le soleil s'enfonce (le creux, point 2) ; « plus tassé » (le ciel passe de 276 à 212
   unités de haut, nappes de nuages resserrées, le bas de la page gagne la place) ; la teinte des colonnes descend derrière les rangées du bas (deux
   rendus essayés : un peu plus bas puis estompée, ou jusqu'en bas de la page ; **il garde jusqu'en bas**, point 6) ; la pluie en bas sur sa ligne de base
   (point 5). Le format de l'heure (« 17:21 », « 12h ») n'a pas changé. La teinte ne dépasse pas 60/256 à l'horizon : au-delà, le rouge d'une forte
   chaleur passe sous le contraste de 4,5:1 sur le bleu du jour (test `les_textes_sous_l_horizon_se_lisent_sur_la_teinte_prolongee`).
11. **Un appui court sur la frise des heures de l'accueil B ouvre la page** (branché le 09/12/2026 dans `main/ecran_principal.cpp` :
   `ui_principal_sur_toucher_heures(ui_ciel72_ouvrir)`). L'accueil donne le pointeur des prévisions qu'il affiche
   (`EntreesPrincipal::previsions`) ; tant que le client qui remplit les prévisions riches n'est pas branché sur l'appareil, ce pointeur est
   nul et la page dit « Météo indisponible ». Vérifié au banc du PC avec un vrai pointeur LVGL (scène `toucher_heures`, qui compile
   `ui_ciel72_ouvrir.cpp` tel quel) ; pas encore sur une carte.
12. **La couverture totale seule est dessinée comme UNE couche de nuages** (09/12/2026, choix d'Axel). Certaines sources, AROME Outre-mer par
   exemple, ne donnent que la couverture de tout le ciel : la réponse de Vigie pour Fort-de-France (capturée le 09/12/2026 vers 16 h 41 UTC)
   a `cloud_cover_pct` à chacune de ses 39 heures, mais ni `cloud_low_pct`, `cloud_mid_pct` ni `cloud_high_pct`, ni lumière, et `sky_hourly` est
   nul. Les trois nappes restaient donc « inconnues » et la page dessinait un ciel **clair**, ce qui disait le contraire de la source.
   - **La règle** est dans `visuel_frises.hpp`, une seule place pour la page et pour la frise des heures de l'accueil :
     `a_des_etages_de_nuages` (au moins une heure de la fenêtre donne un étage bas, moyen ou haut connu, c'est-à-dire entre 0 et 100 : un 0 est une
     mesure) et `couche_de_nuages_pct` (la couverture totale de l'heure, 0 à 100, seulement si la fenêtre n'a aucun étage). **Dès qu'une seule
     heure donne un étage, les étages parlent seuls** et la couverture totale n'est dessinée nulle part : jamais un mélange des deux façons de dire
     la même chose, jamais un total posé sous le nom d'un étage. Le total est lu dans `HeureFrise::nuages_total_pct`, rempli par `vigie_point.hpp`
     (`cloud_cover_pct`) et par `previsions_repli.hpp` (la couverture de chaque heure de la météo de l'écran actuel, donc aussi Open-Meteo, MET
     Norway et NWS quand le cache ne porte pas d'étages).
   - **Où elle est posée : sur la rangée du milieu.** Un total ne dit pas à quelle hauteur sont les nuages : les poser en haut ou en bas
     affirmerait une altitude que la source n'a pas donnée. La rangée du milieu (centre à 80 unités sur les 212 du ciel, épaisseur de 38 unités à
     pleine couverture, opacité 148/255 : celles de la nappe moyenne, et non les 107 des hauts ni les 219 des bas) est à égale distance des deux autres ; elle ne se prétend ni haute ni basse. C'est
     un choix de dessin, pas une mesure : si la couverture vient de nuages hauts seuls, la couche paraît plus épaisse et plus basse qu'elle n'est.
   - **L'étiquette** de la page dit « nuages » (clé de la tuile « nuages » de l'accueil, traduite dans les sept langues), à la hauteur de la couche : jamais
     « moyens » ni « bas », puisque ce n'est pas un étage. Les trois étiquettes d'étages ne s'écrivent que si un étage est connu.
   - **Le reste du ciel suit la couche** comme il suivrait un étage moyen ou bas : la part de soleil sans lumière mesurée vient du total (une lumière
     mesurée l'emporte toujours), les étoiles sont voilées et la lueur de l'aube pâlit. Pour la part de soleil c'est prudent, pas exact : un total
     peut venir de nuages hauts, qui cachent peu le soleil.
   - **La frise des heures de l'accueil B** dessine un trait par heure sur sa rangée du milieu (`trait_couverture` de `ui_frises.cpp`,
     `ColonneHeure::couverture_pct`, même opacité `opacite_nuage`), au lieu de trois rangées de traits. **La frise des 14 jours ne change pas** : elle
     lit des séries d'une heure (`sky_hourly`) que cette source ne donne pas, et ne lit pas la couverture totale.
     *Note du 10/12/2026 ([ADR-0039](0039-ciel-des-frises.md))* : les frises de l'accueil B n'ont plus de traits de nuages ; elles
     dessinent ce même ciel, où la couverture totale est la nappe du milieu, et `trait_couverture` a disparu.
   - **Ce que ça change à l'écran** : seulement les lieux dont la source ne donne aucun étage. Lorient, Strasbourg, Oslo et Adélaïde (Vigie, étages
     connus) sont **identiques au pixel** avant et après, aux deux tailles (rendus du banc comparés par somme de contrôle). Un cache de repli
     qui porte une couverture par heure sans étage dessine désormais une couche au lieu d'un ciel clair.
   - **Mémoire** : `HeureFrise` gagne un entier (64 octets, `static_assert`), `Previsions` reste à 7 800 octets ; `HeureCiel` (20 octets) et
     `ColonneHeure` (56 octets) gardent leur taille, le nouvel octet tient dans le remplissage ; rien n'est ajouté sur la pile.

## Alternatives écartées

- **Des objets LVGL par nuage, par barre et par flèche** : plusieurs centaines d'objets, de la RAM interne et du temps à chaque invalidation ; un seul
  objet qui dessine, plus un tampon d'image, en coûte bien moins.
- **Redessiner le ciel à chaque image** (dégradés, étoiles, nappes à la volée) : le fond ne change que quand les prévisions changent ; le recalculer
  avec les graduations et le tramage à chaque minuterie de 500 ms serait du travail perdu.
- **L'élévation réelle du soleil** pour la courbe : ne dirait rien de plus que le lever et le coucher et rendrait la courbe plate en hiver.
- **Remplacer la page « 14 jours »** : Axel l'a gardée telle quelle.
- **Une teinte qui s'arrête un peu sous l'horizon** (essayée, puis écartée par Axel au profit d'une teinte jusqu'en bas) : elle coûtait moins de mémoire
  (0,9 Mo au lieu de 1,6 Mo sur le Tab5) mais laissait le bas de la page uni sous les rangées de pluie et de vent.

## Ce qui n'est pas fait ou pas vérifié

- **La compilation ESP-IDF** de `ui_ciel72.cpp` et `ui_ciel72_ouvrir.cpp` : le banc PC compile `ui_ciel72.cpp` seul ; la colle (`board.h`, `reseau.h`, `rtc::heure_affichable`) n'est vérifiée que par relecture.
- **Le temps du tracé du ciel** sur le P4 (maths entières sur 400 000 pixels environ) : non mesuré ; la page s'ouvre peut-être avec un instant de retard.
- **La mémoire** : le tampon vient de `lv_malloc` (PSRAM d'abord, `main/lvgl_memoire.cpp`) ; non vérifié sur la carte.
- **L'image sur une dalle** : vue sur les rendus du banc seulement. La 7B (1024x600) n'a pas été essayée.
- Les cinq langues autres que le français et l'anglais (de, nl, es, it, tr) sont écrites par l'IA, pas relues par un locuteur natif.
- **La couche unique** : vue sur les rendus du banc (Fort-de-France, réponse réelle du 09/12/2026) ; la hauteur choisie (milieu) est un parti pris de dessin
  non confirmé sur une carte ; la frise des 14 jours n'a pas de couche ; l'étiquette « nuages » en allemand, néerlandais, espagnol, italien et turc
  est celle de la tuile de l'accueil (écrite par l'IA).
- La flèche de vent est **copiée** de `ui_details.cpp` : à factoriser dans `ui_meteo_dessin.h` quand ce fichier sera libre.

## Ce qui la remettrait en cause

Un tracé trop lent à l'ouverture sur la carte (alors : tampon plus petit, ou calcul découpé sur plusieurs images) ; un manque de PSRAM (tampon
plus bas) ; une source qui donnerait la couverture nuageuse sur un seul étage (alors une seule nappe, à sa vraie hauteur : le point 12 ne traite que le total sans hauteur) ;
une couche unique que l'on prendrait pour de vrais nuages moyens (alors une étiquette ou une forme à part).
