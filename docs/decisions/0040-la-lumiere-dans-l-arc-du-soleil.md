# ADR-0040 — La lumière prévue dans l'arc du soleil : une seule figure pour le soleil

> **English summary.** The sun used to be drawn twice: in the sky, a sunrise-to-sunset arc with a sun disc at its top; at the bottom of
> the page, a separate light row (a flat gold area of the forecast light, and on the days frieze a dotted clear-sky curve over it). Axel
> chose on 11/12/2026 to keep a single figure ("A · l'arc se remplit"): the **sun disc is gone**, and the **forecast light fills the arc**,
> a gold area under the sun curve whose height is "share of sun × height of the curve" (full arc in full sun, nothing when overcast),
> topped with a thin gold line. The separate light rows are removed and the temperature curves take their room. Only hours whose light is
> **known** make an area: the share of sun guessed from the clouds when the light is missing still colours the curve, never an area. Four
> places: the "72 heures" page, the window of one day, the days frieze and the hours frieze of home screen B (which gets a sun arc it did
> not have). Status: **proposed**; seen on PC renders only; compiled for the 7B; **never flashed**.

- **Statut** : **proposée**, écrite le 11/12/2026 d'après le choix d'Axel du même jour parmi trois esquisses rendues avec le vrai code
  (« A · L'arc se remplit », portée : la page « 72 heures » et la frise des heures en plus de la frise des jours et de la fenêtre d'un
  jour ; planches `brouillons/meridien-refonte/arc-lumiere/` du dépôt 00ProjetTab, hors de ce dépôt).
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1 -Scene vigie_point`, LVGL 9.5.0) le 11/12/2026, branche `claude/lumiere-jours`
  sur `main` `b5c3ec0`, en français, 1024x600 et 1280x720, sur les cinq vraies réponses de Vigie de `test/host/donnees/` (Lorient,
  Strasbourg, Oslo, Adélaïde, Fort-de-France) : la page « 14 jours » est **identique au pixel** (cinq rendus à 1024x600) ; l'accueil, les
  gestes des frises, la page « 72 heures » et la fenêtre d'un jour changent comme l'esquisse A ; aucun texte ne déborde (contrôle de
  place, deux tailles). Fort-de-France le montre : le jeudi, dont la source ne donne pas la lumière (avant : le pointillé du ciel clair
  seul), garde un arc vide ; les jours suivants, la lumière vient de leur durée d'ensoleillement (ADR-0039). Compilée pour la Waveshare 7B
  le même jour (ESP-IDF 5.5.5) ; le garde statique de la pile (`tools/pile_statique.py`) passe. **Aucune carte** : jamais flashée.

## Contexte

La page « 72 heures » (ADR-0033), la fenêtre d'un jour (ADR-0038) et la frise des jours de l'accueil B (ADR-0039) dessinaient le soleil deux
fois : dans le ciel, sa course du lever au coucher (une parabole, une image et pas une mesure) avec un disque d'or à son sommet ; en bas,
une ligne à part pour la lumière prévue, une aire d'or très plate et, dans la frise des jours, le pointillé de ce qu'un ciel clair
donnerait. Axel, le 11/12/2026 : « on a besoin que d'une partie », sans le soleil en haut de la courbe, avec la prévision de la lumière
« joliment en graphique ».

## Décision

1. **Plus de disque du soleil** : la trame du ciel (`components/core/include/ecran/visuel_ciel72_trame.hpp`) ne dessine plus le disque de
   midi ; `Trame::rayon_disque` disparaît. La courbe garde sa couleur, pâle sous les nuages, or au grand soleil.
2. **La lumière prévue remplit l'arc** : sous la courbe, une aire d'or dont le haut est à « part de soleil × hauteur de la courbe » au même
   instant (la part de soleil est la lumière mesurée rapportée au ciel clair de Haurwitz, `visuel::part_ciel_clair_pm`) ; l'arc est plein
   au grand soleil, vide par temps couvert. L'aire va de 74 % d'or au sommet de la courbe à 23 % sur l'horizon et son haut est bordé d'un
   trait d'or de 1,8 pixel (à l'échelle de l'écran). Elle est dessinée avant les nappes : les nuages passent devant, comme devant la courbe.
3. **Rien d'inventé** : seules les heures dont la **lumière est connue** (`HeureCiel::lumiere_wm2 >= 0`) font une aire
   (`detail::part_lumiere_pm`) ; entre deux heures connues l'aire va de l'une à l'autre, une heure connue à côté d'une inconnue tient la
   moitié de l'intervalle, sinon rien. La part que le composeur déduit des nuages quand la lumière manque colore la courbe, jamais une aire.
   Limite acceptée : une heure dont le centre est sous l'horizon n'a pas de ciel clair à comparer, sa part vient alors des nuages ; près du
   lever et du coucher l'arc ne fait que quelques pixels.
4. **Quatre endroits, plus de ligne de lumière à part** :
   - la **page « 72 heures »** (`main/ui_ciel72.cpp`) : la ligne de lumière du bas disparaît, la courbe des températures descend et
     grandit à sa place ;
   - la **fenêtre d'un jour** (`main/ui_jour.cpp`) : le bloc de lumière du bas et sa phrase « N h de soleil » disparaissent (la tuile du
     soleil garde les heures de soleil), la courbe des températures grandit ;
   - la **frise des jours de l'accueil B** (`main/ui_principal_b.cpp`, `main/ui_frises.h`) : l'aire de lumière et le pointillé du ciel
     clair du `Supplement` des frises disparaissent ; la courbe des températures descend ;
   - la **frise des heures de l'accueil B** : elle reçoit la course du soleil qu'elle n'avait pas (basse et longue : une colonne y fait
     une heure), avec la lumière dessous ; sa ligne de lumière disparaît et la courbe des températures descend.
5. **Une seule copie de la lumière** : les frises (`components/core/include/ecran/ciel_frises.hpp`) mettent la lumière de chaque heure dans
   le ciel (`ciel.h[i].lumiere_wm2`) au lieu de deux tableaux à part (`Frises::lumiere_wm2`, `Frises::clair_wm2`, retirés : 13 Ko au lieu
   de 15) ; le jour de la fenêtre (`components/core/include/ecran/visuel_jour.hpp`) perd son échelle de lumière (`clair_wm2`,
   `haut_lumiere_wm2`, `lumiere_connue`).

## Conséquences

- Le soleil se lit d'un coup d'œil : la forme de la journée (l'arc) et ce que les nuages en laissent (l'aire).
- La page « 14 jours » ne change pas : elle garde sa lueur dorée des jours de soleil (ADR-0034).
- Les textes « %s h de soleil » et « lumière » restent dans les traductions (leurs indices sont figés).
- Tests : `test/host/test_visuel_ciel72.cpp` (l'arc plein au grand soleil, à moitié pour une part de 500 ‰, aucune aire sans lumière
  connue, la part entre deux heures), `test_ciel_frises.cpp`, `test_visuel_jour.cpp` ; mutations dans `mutations_ciel72.py`,
  `mutations_ciel_frises.py`, `mutations_visuel_jour.py`.
