# Mire de gris : le flash blanc de la 7B, lumière ou dalle ?

**Au 22/12/2026, la question posée ici a sa réponse par les films déjà pris : c'est la dalle ([flash-blanc-7b.md](flash-blanc-7b.md)). La mire reste utile pour confirmer, plus en premier.**

**Statut au 15/12/2026 : préparée, jamais essayée sur la carte.** Le noyau est testé sur le PC (`test/host/test_mire_gris.cpp`, 9 mutations) et le binaire compile ; aucun film n'a encore été pris. Un résultat ira dans la section « Résultats » avec sa ligne « Vu sur ».

## Ce qu'on cherche

Le « flash blanc » ([depannage.md](../depannage.md), « Waveshare 7B: a brief white flash ») est un saut de lumière d'environ 50 ms, la même image dessus, qui tombe pendant une requête HTTPS, une fois sur dix environ, par périodes. Ce qui est établi par des mesures est dans la fiche de dépannage ; ce qui n'a **jamais** été fait, c'est de dire *ce qui* monte :

- **la lumière** : le rétroéclairage (ou son pilote) donne plus de lumière, toutes les zones de l'image sont multipliées par le même facteur, le noir compris ;
- **la dalle** : son niveau de noir ou sa courbe de gris change, les zones sombres montent beaucoup plus, en proportion, que les claires.

Treize barres de gris, filmées pendant que la carte fait ses requêtes, répondent à cette question : on compare chaque barre, en lumière linéaire, avant le flash et à son pic.

## Ce que fait le binaire de mesure

`.\tools\idf.ps1 -DMERIDIEN_MIRE_GRIS=ON build` (option **désactivée par défaut**, jamais dans le binaire normal). Après la première image de l'accueil, `main/mire_gris.cpp` charge un écran noir avec :

- treize barres verticales de pleine hauteur, de largeur égale (la dernière prend le reste), du plus sombre à gauche au plus clair à droite : niveaux sRGB 8 bits `0, 8, 16, 24, 32, 48, 64, 96, 128, 160, 192, 224, 255` (R = G = B). Ce sont des multiples de 8 : en RGB565 (le format de la dalle) ils restent des gris purs ;
- un carré blanc de 48 px au coin haut-gauche, sur la barre noire, pour que le film retrouve le coin de la dalle.

Géométrie, niveaux et zones de mesure : `components/core/include/ecran/mire_gris.hpp`. Une minuterie d'une seconde remet la mire si un autre écran la recouvre (le journal le dit).

**Tout le reste du firmware tourne comme d'habitude** : Wi-Fi, requêtes de la météo, des alertes et de la mer, serveur web. C'est ce qui fait flasher la carte. La veille de l'écran n'est pas armée (rien dans `main/` n'appelle `board_sleep_configure`).

## Mise en place

1. **Flash** : seulement sur demande explicite d'Axel, par la recette du skill `flasher-meridien` (quatre images, NVS intacte, MAC relue, verrous). Le Wi-Fi est compilé dans le binaire : **ne jamais le partager**.
2. **Luminosité** : la laisser comme réglée, ou la mettre à **100 %** par la page de réglages. À 100 % la broche du rétroéclairage est fixe, le PWM ne peut donc rien y changer : une hausse de lumière ne peut venir que du pilote de LED, de son alimentation ou de la dalle. C'est la mesure la plus nette.
3. **Pièce sombre**, la 7B posée, le téléphone fixé sur un support (pas à la main), l'écran bien en face pour éviter reflets et franges de moiré.
4. **Téléphone** : vidéo 1080p à **60 images/s** (la cadence réelle est lue dans le fichier), zoom ×1, **exposition et mise au point verrouillées** (appui long sur le viseur, sur la dalle). Le bouton photo ne suffit pas : l'exposition automatique du téléphone suit les flashs et masque le saut.
5. **Essai de 10 s d'abord**, puis `python tools/analyser_mire.py --exposition essai.mp4` : il dit si les barres sombres sortent assez au-dessus du bruit, si les claires ne saturent pas toutes, et si l'exposition bouge encore. Corriger avant de lancer le vrai film.
6. **Le vrai film** : le plus long possible, par morceaux de 10 à 15 minutes (le flash vient par périodes : une heure sans rien est possible). Vérifier la place libre du téléphone avant. Noter l'heure de chaque « encore un » dit à voix haute ou écrit, elle sert à recouper.

## Analyse

```powershell
python tools/analyser_mire.py film.mp4 --sortie resultats      # sans -I : OpenCV est installé chez l'utilisateur
python tools/analyser_mire.py film.mp4 --zone x0,y0,x1,y1       # si le cadre de la dalle n'est pas trouvé tout seul
python tools/analyser_mire.py --autotest                        # le script sur de faux films (flashs de lumière, de dalle, dérive d'exposition)
```

Sortie : `mesures_barres.csv` (luminance de chaque barre, image par image), `flashs.csv`, `resume.txt`. Pour chaque flash : durée, image du pic, tableau barre par barre (niveau avant, au pic, rapport en lumière linéaire) et verdict :

| Ce qu'on voit | Ce que ça veut dire |
| --- | --- |
| Toutes les barres, la noire comprise, montent du même rapport | **multiplicatif** : de la lumière en plus (rétroéclairage ou son pilote) |
| Les barres sombres montent beaucoup plus que les claires, ou la noire monte d'une quantité fixe | **additif** : la dalle (niveau de noir, courbe, tensions de référence) |
| Ni l'un ni l'autre, ou erreurs voisines | indéterminé : refaire avec une exposition mieux réglée |
| Aucune hausse mesurable alors qu'on a vu le flash | le téléphone n'a pas vu le saut (exposition, zone) : à contrôler avant de conclure |

**Recouper avec les requêtes** : l'heure d'un flash est l'heure de début du film (nom du fichier du téléphone, en UTC) plus le `temps_s` de `flashs.csv`. Les heures des requêtes viennent du journal série (`tools` de capture, sans redémarrer la carte) ou du journal de l'API de Vigie.

## Limites, dites d'avance

- Le téléphone applique **sa propre courbe de tons** et une exposition automatique : le verdict est un **indice**, pas une preuve. Seul un oscilloscope sur la tension de retour du pilote de LED et sur le 5 V trancherait.
- La mire est **statique** : l'accueil normal se repeint, pas elle. Si les flashs disparaissent avec la mire, c'est un résultat en soi (ce que LVGL envoie à la dalle pendant les requêtes compte) ; il faudra alors refaire l'essai avec une mire qui bouge.
- Treize barres seulement : la courbe de la dalle est lue en treize points.
- Le blanc (255) sature le téléphone ; il ne sert pas à la mesure, pas plus que les barres sous le bruit.

## Retour au binaire normal

Reflasher `main` par la recette de `flasher-meridien` (les réglages restent, la NVS n'est pas écrite). La version affichée par `/api/status` dit lequel tourne.

## Résultats

Aucun encore. Chaque résultat portera : carte, révision d'écran, commit du binaire, date, luminosité réglée, téléphone et réglages de film.
