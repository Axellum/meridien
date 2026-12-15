#!/usr/bin/env python3
"""Analyse d'un film de la MIRE DE GRIS : les flashs de l'écran sont-ils multiplicatifs ou additifs ?

Contexte. Une Waveshare 7B (dalle 1024x600) s'éclaircit par moments, environ 50 ms (3 à 4 images à 60 i/s), avec la même image
dessus. Deux causes possibles, que la mire de gris permet de départager en filmant l'écran avec un téléphone :
  - MULTIPLICATIF (rétroéclairage qui monte) : chaque zone est multipliée par le même facteur k en lumière linéaire ;
  - ADDITIF (niveau de noir ou gamma de la dalle) : chaque zone gagne le même incrément d en lumière linéaire, donc les barres
    sombres montent beaucoup en proportion et les claires à peine.

La mire (écran noir, 13 barres verticales de pleine hauteur, de largeur égale : 1024 // 13 = 78 px, la dernière absorbe le reste)
porte les niveaux sRGB 8 bits R=G=B = 0, 8, 16, 24, 32, 48, 64, 96, 128, 160, 192, 224, 255 de gauche à droite, plus un carré
blanc de 48x48 px dans le coin haut-gauche de la dalle (il repère le coin et recouvre le haut de la barre 0).

Usage (PowerShell ou Git Bash, depuis la racine du dépôt ; python SANS -I : OpenCV et numpy sont installés chez l'utilisateur) :
    python tools/analyser_mire.py film.mp4 [--zone x0,y0,x1,y1] [--sortie dossier] [--seuil 0.04]
    python tools/analyser_mire.py --exposition film_d_essai.mp4 [--zone x0,y0,x1,y1] [--sortie dossier]
    python tools/analyser_mire.py --autotest
Dépendances : numpy et opencv-python seulement (ffmpeg, s'il est dans le PATH, sert uniquement à l'autotest).

Mode flashs (film.mp4)
  1. Lecture image par image, cadence lue dans le film (60 si elle manque), rotation automatique de OpenCV désactivée : le film
     du Pixel porte une rotation de -180, l'image brute peut donc être retournée de 180 degrés. Les images sont numérotées à
     partir de 0 ; temps = numéro / cadence.
  2. Cadre de la dalle : `--zone x0,y0,x1,y1` (coordonnées de l'image lue, x1 et y1 exclus). Sans `--zone` : boîte englobante
     des pixels nettement plus clairs que le fond sur l'image médiane de la première seconde (une image sur trois au plus,
     20 en tout, pour tenir en mémoire sur un film 4K ; le carré blanc donne le coin proche, la barre blanche le coin opposé),
     rétrécie de 0,5 %. Si cela échoue, le script le dit et demande `--zone`.
  3. Ordre des barres : lu sur l'image médiane ; niveaux croissants de gauche à droite = film à l'endroit, décroissants = film
     retourné (les barres sont alors remises dans l'ordre de la mire, y compris la marge du haut) ; autre désordre (à une
     tolérance près) = arrêt avec « zone mal posée ». L'ordre est revérifié sur le film entier.
  4. Mesure par image et par barre, sur la zone centrale (on ignore les 15 % du haut de la barre et 20 % de la largeur de chaque
     côté) : moyenne de la luminance Y = 0,299 R + 0,587 G + 0,114 B et des trois canaux.
  5. Détection : chaque barre est comparée à sa référence glissante (médiane des images t-30 à t-4, soit les 30 images
     précédentes moins les 3 dernières ; aucune détection avant l'image 30, ce qui gère un film qui commence par un flash).
     Une image est « en flash » si la médiane de la hausse relative, sur les barres non saturées (niveau < 245) et au-dessus du
     bruit (niveau > 6), dépasse `--seuil` (0,04). Les images consécutives (une image creuse tolérée) forment un événement.
     Un événement est une DÉRIVE (exposition automatique du téléphone), pas un flash, s'il dure plus de 400 ms OU si le niveau
     ne revient pas à la référence après lui (ajout : une marche d'exposition rapide dure moins de 400 ms contre une référence
     glissante, mais reste en haut). Les dérives séparées de moins de 30 images sont réunies en une seule (une hausse lente qui
     frôle le seuil donnerait des éclats d'une image à répétition).
  6. Par flash : référence = médiane des images avant, pic = image de hausse maximale, durée. Niveaux passés en lumière linéaire
     par (niveau/255)^2,2. Sur les barres exploitables (non saturées avant et au pic, référence > 6) : modèle MULTIPLICATIF
     pic = k x réf (k par moindres carrés : somme(pic x réf) / somme(réf^2)) et modèle ADDITIF pic = réf + d (d par moindres
     carrés : moyenne de pic - réf), chacun avec l'erreur quadratique moyenne RELATIVE (racine de la moyenne de ((pic -
     modèle) / pic)^2). Verdict : « multiplicatif (rétroéclairage) » si l'erreur additive est au moins 2 fois la multiplicative,
     « additif (dalle) » dans le cas inverse, sinon « indéterminé ». d est exprimé en fraction de la pleine échelle linéaire.
  Réserve : le téléphone applique sa propre courbe de tons et son exposition automatique : le verdict est un INDICE, pas une
  preuve.
  Fichiers écrits dans `--sortie` (défaut : `<film>_analyse` à côté du film) : mesures_barres.csv (image;temps_s;b00..b12,
  luminance), mesures_canaux.csv (image;temps_s;barre;r;g;b), flashs.csv (flashs et dérives), resume.txt (le texte imprimé),
  controle_zone.png (l'image médiane avec la zone et les 13 rectangles de mesure : à regarder si le résultat étonne).
  Code de sortie : 0 = analyse faite (même sans flash) ; 2 = film illisible, cadre introuvable ou zone mal posée.

Mode exposition (`--exposition film.mp4`, film d'essai d'environ 10 s, à faire AVANT la vraie prise)
  Détecte le cadre et lit les barres comme ci-dessus, imprime le niveau médian de chaque barre et juge l'exposition :
  (1) les barres pilotes 64, 96, 128 sortent entre 60 et 235 (192, 224 et 255 peuvent saturer) ; (2) les barres 8 et 16 dépassent
  le noir de la barre 0 d'au moins 6 niveaux (sinon trop sombre : les flashs additifs ne seraient pas mesurables) ; (3) les niveaux
  croissent dans l'ordre de la mire sans inversion de plus de 2 niveaux ; (4) l'écart-type temporel de chaque barre ne dépasse pas
  2 % de son niveau (sinon « exposition non verrouillée »). Deux choix de ma part pour ce critère : les barres sous 30 ou saturées
  en sont exclues (leur bruit absolu minuscule ferait un écart relatif énorme ou nul), et l'écart-type est calculé après un filtre
  médian de 9 images, pour qu'un flash isolé de 3 à 4 images (le défaut qu'on cherche) ne passe pas pour une exposition qui bouge.
  Verdict « exposition OK » ou une phrase qui dit quoi corriger.
  Code de sortie : 0 = exposition OK ; 1 = à corriger (ou cadre introuvable / mal posé) ; 2 = film illisible.

Autotest (`--autotest`) : fabrique des films synthétiques dans le dossier temporaire de l'utilisateur (1280x720, 60 i/s, 30 s : la
mire en perspective douce aux 3/4 de l'image sur un fond gris sombre, bruit gaussien, léger défilement d'exposition ; 3 flashs
multiplicatifs k = 1,6, 2 flashs additifs d = 0,05, une dérive de 6 % sur 2 s qui ne doit rien produire, une marche d'exposition
de 12 % et une montée de 50 % sur 2 s qui doivent sortir en « dérive »), à l'endroit puis retournés de 180 degrés, et trois films
d'exposition de 10 s en 640x360 (correct avec un flash isolé : doit passer ; trop sombre et exposition qui dérive : doivent échouer).
Code de sortie 0 si tout passe, 1 sinon, avec le détail des écarts. Les fichiers temporaires sont supprimés.

NON VÉRIFIÉ : aucun vrai film du Pixel n'a servi ; la caméra simulée suit exactement (niveau/255)^2,2, ce que le téléphone ne fait pas.
"""

import argparse
import contextlib
import csv
import io
import math
import shutil
import subprocess
import sys
import tempfile
import warnings
from dataclasses import dataclass
from pathlib import Path

import cv2
import numpy as np

NIVEAUX = (0, 8, 16, 24, 32, 48, 64, 96, 128, 160, 192, 224, 255)
NB_BARRES = len(NIVEAUX)
LARGEUR_DALLE = 1024
HAUTEUR_DALLE = 600
LARGEUR_BARRE = LARGEUR_DALLE // NB_BARRES  # 78 px ; la dernière barre absorbe le reste (88 px)
BORDS = tuple(i * LARGEUR_BARRE / LARGEUR_DALLE for i in range(NB_BARRES)) + (1.0,)
MARGE_HAUT = 0.15  # part du haut de chaque barre ignorée (carré blanc du coin)
MARGE_COTE = 0.20  # part de la largeur de chaque barre ignorée de chaque côté
GAMMA = 2.2
POIDS_Y = np.array([0.299, 0.587, 0.114])
FPS_DEFAUT = 60.0
FENETRE_REF = 30  # images regardées avant l'image courante...
EXCLUES_REF = 3  # ...dont on écarte les 3 plus récentes (début d'un flash en cours)
NIVEAU_BRUIT = 6.0  # une barre de référence à 6 ou moins est dans le bruit
NIVEAU_SATURE = 245.0
DUREE_MAX_FLASH_MS = 400.0
ECART_FUSION_DERIVES = FENETRE_REF  # images : deux dérives plus proches que cela n'en font qu'une
SEUIL_DEFAUT = 0.04
MARGE_CADRE = 0.005  # le cadre détecté est rétréci de 0,5 % de chaque dimension
RAPPORT_VERDICT = 2.0
RESERVE = (
    "Réserve : le téléphone applique sa propre courbe de tons et son exposition automatique ; ce verdict est un indice, "
    "pas une preuve."
)

# Mode exposition
PILOTES = (6, 7, 8)  # barres 64, 96, 128
PILOTE_MIN, PILOTE_MAX = 60.0, 235.0
ECART_NOIR_MIN = 6.0
INVERSION_MAX = 2.0
CROISSANCE_MIN = 10.0  # niveaux gagnés de la barre 32 à la barre 160
VERROU_MAX = 0.02
VERROU_NIVEAU_MIN = 30.0
FILTRE_EXPOSITION = 9  # images du filtre médian avant l'écart-type (ignore un flash de 3 à 4 images)


class ErreurMire(Exception):
    """Cadre introuvable, zone mal posée ou barres non reconnues (le message dit quoi faire)."""


class ErreurFilm(ErreurMire):
    """Film illisible."""


@dataclass
class Mesures:
    """Ce que la lecture du film a mesuré, dans l'ordre de la mire (barre 0 = niveau 0)."""

    fps: float
    zone: tuple[int, int, int, int]
    retourne: bool
    luminance: np.ndarray  # (images, 13)
    canaux: np.ndarray  # (images, 13, 3) en R, G, B
    mediane: np.ndarray  # image grise médiane de la première seconde


@dataclass
class Evenement:
    """Une hausse de luminance : un flash, ou une dérive d'exposition (genre « derive »)."""

    genre: str
    debut: int
    fin: int
    pic: int
    duree_ms: float
    hausse: float
    reference: np.ndarray
    niveaux_pic: np.ndarray
    utilisables: np.ndarray
    k: float | None = None
    err_mult: float | None = None
    d: float | None = None
    err_add: float | None = None
    verdict: str = ""


class Rapport:
    """Imprime et garde les lignes (resume.txt) ; `silencieux` pour l'autotest."""

    def __init__(self, silencieux=False):
        self.silencieux = silencieux
        self.lignes = []

    def __call__(self, texte=""):
        self.lignes.append(texte)
        if not self.silencieux:
            print(texte)


def fr(valeur, decimales=1):
    """Nombre au format français (virgule)."""
    return f"{valeur:.{decimales}f}".replace(".", ",")


def fr_signe(valeur, decimales=1):
    """Nombre au format français avec son signe (+2,7 ou -0,4)."""
    if round(valeur, decimales) == 0:
        valeur = 0.0  # pas de « -0,0 »
    return f"{valeur:+.{decimales}f}".replace(".", ",")


def lire_zone(texte):
    """Lit `x0,y0,x1,y1` (entiers, x1 > x0 et y1 > y0)."""
    try:
        x0, y0, x1, y1 = (int(v) for v in texte.split(","))
    except ValueError:
        raise ErreurMire(f"--zone attend quatre entiers x0,y0,x1,y1 (reçu « {texte} »)") from None
    if x1 <= x0 or y1 <= y0 or min(x0, y0) < 0:
        raise ErreurMire(f"--zone incohérente : {texte} (il faut 0 <= x0 < x1 et 0 <= y0 < y1)")
    return x0, y0, x1, y1


def lineaire(niveaux):
    """Niveau 0-255 -> lumière linéaire (0 à 1) par l'inverse du gamma."""
    return (np.asarray(niveaux, dtype=float) / 255.0) ** GAMMA


# --- lecture du film -------------------------------------------------------------------------------------------------


def ouvrir_film(chemin):
    """Ouvre le film sans rotation automatique (l'image brute peut être retournée de 180 degrés)."""
    capture = cv2.VideoCapture(str(chemin))
    if not capture.isOpened():
        raise ErreurFilm(f"film illisible : {chemin}")
    capture.set(cv2.CAP_PROP_ORIENTATION_AUTO, 0)
    return capture


def cadence(capture):
    """Cadence lue dans le film ; 60 si elle manque ou n'a pas de sens."""
    fps = capture.get(cv2.CAP_PROP_FPS)
    return fps if math.isfinite(fps) and 1.0 < fps < 1000.0 else FPS_DEFAUT


def image_mediane(chemin):
    """Image grise médiane de la première seconde (une image sur `pas`, 20 au plus) et cadence."""
    capture = ouvrir_film(chemin)
    piles = []
    try:
        fps = cadence(capture)
        pas = max(1, round(fps / 20))
        for numero in range(max(1, round(fps))):
            lu, image = capture.read()
            if not lu:
                break
            if numero % pas == 0:
                piles.append(cv2.cvtColor(image, cv2.COLOR_BGR2GRAY))
    finally:
        capture.release()
    if not piles:
        raise ErreurFilm(f"aucune image lue dans {chemin}")
    return np.median(np.stack(piles), axis=0).astype(np.float32), fps


def detecter_cadre(gris):
    """Boîte englobante (x0, y0, x1, y1) des pixels nettement plus clairs que le fond, rétrécie de MARGE_CADRE."""
    lisse = cv2.GaussianBlur(gris, (0, 0), 2.0)
    bas, haut = np.percentile(lisse, [5, 99.9])
    if haut - bas < 40:
        raise ErreurMire(
            "image trop uniforme : aucune mire visible (trop sombre ?). Donner la zone avec --zone x0,y0,x1,y1"
        )
    masque = (lisse > bas + 0.5 * (haut - bas)).astype(np.uint8)
    nombre, _, stats, _ = cv2.connectedComponentsWithStats(masque, connectivity=8)
    gardes = [stats[i] for i in range(1, nombre) if stats[i, cv2.CC_STAT_AREA] >= 0.0002 * masque.size]
    if not gardes:
        raise ErreurMire("aucune zone claire repérée. Donner la zone avec --zone x0,y0,x1,y1")
    x0 = min(int(s[cv2.CC_STAT_LEFT]) for s in gardes)
    y0 = min(int(s[cv2.CC_STAT_TOP]) for s in gardes)
    x1 = max(int(s[cv2.CC_STAT_LEFT] + s[cv2.CC_STAT_WIDTH]) for s in gardes)
    y1 = max(int(s[cv2.CC_STAT_TOP] + s[cv2.CC_STAT_HEIGHT]) for s in gardes)
    verifier_forme_cadre(x1 - x0, y1 - y0, gris.shape)
    mx, my = max(2, round(MARGE_CADRE * (x1 - x0))), max(2, round(MARGE_CADRE * (y1 - y0)))
    return x0 + mx, y0 + my, x1 - mx, y1 - my


def verifier_forme_cadre(largeur, hauteur, forme):
    """Le cadre trouvé doit ressembler à la dalle (1024x600, rapport 1,71) et occuper une part notable de l'image."""
    rapport = largeur / hauteur
    part = largeur * hauteur / (forme[0] * forme[1])
    if not 1.25 <= rapport <= 2.4 or part < 0.05:
        raise ErreurMire(
            f"cadre non détecté (boîte {largeur}x{hauteur}, rapport {fr(rapport, 2)}, part de l'image {fr(100 * part, 0)} %, "
            f"attendu : rapport 1,71). Donner la zone avec --zone x0,y0,x1,y1"
        )


def rectangles(largeur, hauteur, symetrique=False):
    """Rectangles de mesure (ya, yb, xa, xb) des 13 barres, dans l'orientation de la mire.

    On ignore MARGE_HAUT du haut (et du bas si `symetrique`, pour juger l'orientation) et MARGE_COTE de chaque côté.
    """
    haut = round(MARGE_HAUT * hauteur)
    bas = hauteur - (haut if symetrique else 0)
    rects = []
    for i in range(NB_BARRES):
        a, b = BORDS[i] * largeur, BORDS[i + 1] * largeur
        marge = MARGE_COTE * (b - a)
        rects.append((haut, bas, round(a + marge), round(b - marge)))
    if any(yb - ya < 2 or xb - xa < 2 for ya, yb, xa, xb in rects):
        raise ErreurMire(f"zone trop petite ({largeur}x{hauteur}) pour mesurer 13 barres")
    return rects


def rects_dans_image(zone, retourne):
    """Rectangles de mesure en coordonnées de l'image lue (si le film est retourné, la mire est tournée de 180 degrés)."""
    x0, y0, x1, y1 = zone
    largeur, hauteur = x1 - x0, y1 - y0
    sortie = []
    for ya, yb, xa, xb in rectangles(largeur, hauteur):
        if retourne:
            ya, yb, xa, xb = hauteur - yb, hauteur - ya, largeur - xb, largeur - xa
        sortie.append((y0 + ya, y0 + yb, x0 + xa, x0 + xb))
    return sortie


def sens_des_barres(niveaux):
    """False si les niveaux croissent de gauche à droite, True s'ils décroissent (film retourné), sinon ErreurMire."""
    n = np.asarray(niveaux, dtype=float)
    plage = n.max() - n.min()
    liste = " ".join(fr(v, 0) for v in n)
    if plage < 20:
        raise ErreurMire(
            f"contraste insuffisant entre les barres (niveaux {liste}) : zone mal posée ou image trop sombre"
        )
    ecart = np.diff(n)
    tolerance = max(4.0, 0.04 * plage)
    if (ecart >= -tolerance).all() and n[-1] - n[0] > 0.5 * plage:
        return False
    if (ecart <= tolerance).all() and n[0] - n[-1] > 0.5 * plage:
        return True
    raise ErreurMire(
        f"les barres ne sont ni croissantes ni décroissantes (niveaux {liste}) : la zone est mal posée. "
        "Donner la zone avec --zone x0,y0,x1,y1"
    )


def niveaux_sur_mediane(gris, zone):
    """Niveau moyen de chaque barre sur l'image médiane (marge haute ET basse : l'orientation n'est pas encore connue)."""
    x0, y0, x1, y1 = zone
    morceau = gris[y0:y1, x0:x1]
    return [cv2.mean(morceau[ya:yb, xa:xb])[0] for ya, yb, xa, xb in rectangles(x1 - x0, y1 - y0, symetrique=True)]


def mesurer_barres(image, rects):
    """Moyenne R, G, B de chaque rectangle de l'image BGR : tableau (13, 3)."""
    sortie = np.empty((len(rects), 3))
    for i, (ya, yb, xa, xb) in enumerate(rects):
        bleu, vert, rouge, _ = cv2.mean(image[ya:yb, xa:xb])
        sortie[i] = (rouge, vert, bleu)
    return sortie


def lire_barres(chemin, rects):
    """Mesure les 13 barres sur chaque image du film : tableau (images, 13, 3) en R, G, B."""
    capture = ouvrir_film(chemin)
    mesures = []
    try:
        while True:
            lu, image = capture.read()
            if not lu:
                break
            mesures.append(mesurer_barres(image, rects))
    finally:
        capture.release()
    if not mesures:
        raise ErreurFilm(f"aucune image lue dans {chemin}")
    return np.array(mesures)


def mesurer_film(chemin, zone, parler):
    """Cadre, orientation et mesure des 13 barres sur tout le film (ErreurMire si la zone est mal posée)."""
    gris, fps = image_mediane(chemin)
    hauteur, largeur = gris.shape
    if zone is None:
        zone = detecter_cadre(gris)
        parler(f"Cadre détecté : x0,y0,x1,y1 = {','.join(str(v) for v in zone)} (image {largeur}x{hauteur})")
    elif zone[2] > largeur or zone[3] > hauteur:
        raise ErreurMire(f"--zone sort de l'image ({largeur}x{hauteur}) : {zone}")
    else:
        parler(f"Zone donnée : x0,y0,x1,y1 = {','.join(str(v) for v in zone)} (image {largeur}x{hauteur})")
    retourne = sens_des_barres(niveaux_sur_mediane(gris, zone))
    parler("Film retourné de 180 degrés : ordre des barres inversé." if retourne else "Film à l'endroit.")
    rgb = lire_barres(chemin, rects_dans_image(zone, retourne))
    luminance = rgb @ POIDS_Y
    if sens_des_barres(np.median(luminance, axis=0)):
        raise ErreurMire("l'ordre des barres change au cours du film : zone mal posée ou téléphone déplacé")
    parler(f"{len(luminance)} images à {fr(fps, 2)} i/s ({fr(len(luminance) / fps, 1)} s).")
    return Mesures(fps, zone, retourne, luminance, rgb, gris)


# --- détection des flashs --------------------------------------------------------------------------------------------


def references(luminance):
    """Référence glissante : ref[t] = médiane des images t-30 à t-4 ; NaN avant l'image 30."""
    nombre = len(luminance)
    ref = np.full(luminance.shape, np.nan)
    longueur = FENETRE_REF - EXCLUES_REF
    if nombre > FENETRE_REF:
        fenetres = np.lib.stride_tricks.sliding_window_view(luminance, longueur, axis=0)
        ref[FENETRE_REF:] = np.median(fenetres, axis=2)[: nombre - FENETRE_REF]
    return ref


def hausses(niveaux, ref):
    """Hausse relative (niveaux - ref) / ref des barres exploitables et sa médiane par image (NaN s'il y en a moins de 3)."""
    valide = (ref > NIVEAU_BRUIT) & (ref < NIVEAU_SATURE) & (niveaux < NIVEAU_SATURE)
    with np.errstate(divide="ignore", invalid="ignore"):
        relative = np.where(valide, (niveaux - ref) / ref, np.nan)
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", RuntimeWarning)
        mediane = np.nanmedian(relative, axis=-1)
    mediane = np.where(valide.sum(axis=-1) < 3, np.nan, mediane)
    return relative, mediane


def regrouper(en_flash):
    """Groupes (debut, fin) d'images consécutives en flash, une image creuse tolérée."""
    groupes = []
    for i in np.flatnonzero(en_flash):
        if groupes and i - groupes[-1][1] <= 2:
            groupes[-1][1] = int(i)
        else:
            groupes.append([int(i), int(i)])
    return [(a, b) for a, b in groupes]


def classer(mesures, ref, debut, fin, seuil):
    """('flash', '') ou ('derive', motif) : durée de plus de 400 ms, ou niveau qui ne revient pas à la référence."""
    duree = (fin - debut + 1) * 1000.0 / mesures.fps
    if duree > DUREE_MAX_FLASH_MS:
        return "derive", f"hausse de {fr(duree, 0)} ms, plus de {fr(DUREE_MAX_FLASH_MS, 0)} ms"
    apres = mesures.luminance[fin + 2 : fin + 11]
    if len(apres) >= 3:
        _, par_image = hausses(apres, np.broadcast_to(ref[debut], apres.shape))
        reste = np.nanmedian(par_image) if np.isfinite(par_image).any() else np.nan
        if reste > seuil / 2:
            return "derive", f"le niveau ne revient pas (+{fr(100 * reste, 1)} % après l'événement)"
    return "flash", ""


def ajuster(ref_niveaux, pic_niveaux):
    """Ajuste les modèles multiplicatif et additif ; (utilisables, k, err_mult, d, err_add), None s'il y a trop peu de barres."""
    utilisables = (ref_niveaux > NIVEAU_BRUIT) & (ref_niveaux < NIVEAU_SATURE) & (pic_niveaux < NIVEAU_SATURE)
    if utilisables.sum() < 4:
        return utilisables, None, None, None, None
    ref, pic = lineaire(ref_niveaux[utilisables]), lineaire(pic_niveaux[utilisables])
    k = float((pic * ref).sum() / (ref * ref).sum())
    d = float((pic - ref).mean())
    return utilisables, k, erreur_relative(pic, k * ref), d, erreur_relative(pic, ref + d)


def erreur_relative(observe, modele):
    """Erreur quadratique moyenne relative : racine de la moyenne de ((observé - modèle) / observé)^2."""
    return float(np.sqrt(np.mean(((observe - modele) / observe) ** 2)))


def verdict_modeles(err_mult, err_add):
    """Verdict selon le rapport des deux erreurs (au moins 2 fois plus petite pour trancher)."""
    if err_mult is None:
        return "indéterminé (moins de 4 barres exploitables)"
    if err_add > 0 and err_add >= RAPPORT_VERDICT * err_mult:
        return "multiplicatif (rétroéclairage)"
    if err_mult > 0 and err_mult >= RAPPORT_VERDICT * err_add:
        return "additif (dalle)"
    return "indéterminé"


def construire_evenement(mesures, ref, par_image, debut, fin, seuil):
    """Événement complet (genre, pic, durée, modèles, verdict) pour les images debut à fin."""
    genre, motif = classer(mesures, ref, debut, fin, seuil)
    segment = np.where(np.isnan(par_image[debut : fin + 1]), -np.inf, par_image[debut : fin + 1])
    pic = debut + int(np.argmax(segment))
    niveaux_pic = mesures.luminance[pic]
    utilisables, k, err_mult, d, err_add = ajuster(ref[debut], niveaux_pic)
    evenement = Evenement(
        genre,
        debut,
        fin,
        pic,
        (fin - debut + 1) * 1000.0 / mesures.fps,
        float(par_image[pic]),
        ref[debut],
        niveaux_pic,
        utilisables,
        k,
        err_mult,
        d,
        err_add,
    )
    evenement.verdict = f"dérive : {motif}" if genre == "derive" else verdict_modeles(err_mult, err_add)
    return evenement


def fusionner_derives(evenements, fps):
    """Réunit les dérives proches : une hausse lente qui frôle le seuil donne des éclats d'une image à répétition."""
    sortie = []
    for e in evenements:
        precedent = sortie[-1] if sortie else None
        if precedent and e.genre == precedent.genre == "derive" and e.debut - precedent.fin <= ECART_FUSION_DERIVES:
            precedent.fin = e.fin
            precedent.duree_ms = (precedent.fin - precedent.debut + 1) * 1000.0 / fps
            precedent.verdict = f"dérive : hausses répétées de l'image {precedent.debut} à {precedent.fin}"
        else:
            sortie.append(e)
    return sortie


def detecter_evenements(mesures, seuil):
    """Tous les événements du film, dans l'ordre du temps (ErreurMire si le film est trop court)."""
    if len(mesures.luminance) <= FENETRE_REF:
        raise ErreurMire(f"film trop court : {len(mesures.luminance)} images, il en faut plus de {FENETRE_REF}")
    ref = references(mesures.luminance)
    _, par_image = hausses(mesures.luminance, ref)
    with np.errstate(invalid="ignore"):
        en_flash = par_image > seuil
    evenements = [construire_evenement(mesures, ref, par_image, a, b, seuil) for a, b in regrouper(en_flash)]
    return fusionner_derives(evenements, mesures.fps)


# --- compte rendu ----------------------------------------------------------------------------------------------------


def motif_exclusion(ref, pic):
    """Raison pour laquelle une barre n'entre pas dans l'ajustement (chaîne vide si elle y entre)."""
    if ref <= NIVEAU_BRUIT:
        return "bruit"
    if ref >= NIVEAU_SATURE or pic >= NIVEAU_SATURE:
        return "saturée"
    return ""


def tableau_flash(evenement):
    """Lignes du tableau barre par barre : niveau avant, au pic, rapport en lumière linéaire."""
    lignes = ["    barre  mire   avant     pic   rapport lin.  retenue"]
    rapports = lineaire(evenement.niveaux_pic) / np.maximum(lineaire(evenement.reference), 1e-12)
    for i in range(NB_BARRES):
        avant, pic = evenement.reference[i], evenement.niveaux_pic[i]
        motif = motif_exclusion(avant, pic)
        rapport = fr(rapports[i], 2) if avant > 1.0 else "-"
        lignes.append(
            f"     b{i:02d}  {NIVEAUX[i]:>4}  {fr(avant):>6}  {fr(pic):>6}  {rapport:>12}  {'oui' if not motif else 'non (' + motif + ')'}"
        )
    return lignes


def decrire_flash(parler, numero, evenement, fps):
    """Imprime le détail d'un flash : durée, tableau, ajustements, verdict."""
    temps = evenement.pic / fps
    parler(f"Flash n° {numero} : pic à l'image {evenement.pic} ({fr(temps, 2)} s)")
    parler(
        f"  durée {fr(evenement.duree_ms)} ms (images {evenement.debut} à {evenement.fin}), "
        f"hausse médiane +{fr(100 * evenement.hausse)} % sur les barres exploitables"
    )
    for ligne in tableau_flash(evenement):
        parler(ligne)
    if evenement.k is None:
        parler("  ajustement impossible : moins de 4 barres exploitables")
    else:
        parler(f"  multiplicatif : k = {fr(evenement.k, 3)}  erreur relative {fr(evenement.err_mult, 4)}")
        parler(
            f"  additif       : d = {fr(evenement.d, 4)} (de la pleine échelle linéaire)  erreur relative {fr(evenement.err_add, 4)}"
        )
    parler(f"  Verdict : {evenement.verdict}")
    parler()


def bilan(parler, evenements):
    """Résumé de fin : nombre de flashs, de dérives, répartition des verdicts, réserve."""
    flashs = [e for e in evenements if e.genre == "flash"]
    derives = [e for e in evenements if e.genre == "derive"]
    parler(f"Bilan : {len(flashs)} flash(s), {len(derives)} dérive(s) ignorée(s).")
    for numero, e in enumerate(derives, 1):
        parler(f"  dérive {numero} : images {e.debut} à {e.fin} ({fr(e.duree_ms, 0)} ms), {e.verdict}")
    if flashs:
        for verdict in sorted({e.verdict for e in flashs}):
            parler(f"  {sum(e.verdict == verdict for e in flashs)} flash(s) : {verdict}")
    parler(RESERVE)


def ecrire_csv(chemin, entete, lignes):
    """CSV séparé par des points-virgules, nombres avec point décimal."""
    with open(chemin, "w", newline="", encoding="utf-8") as fichier:
        ecrivain = csv.writer(fichier, delimiter=";")
        ecrivain.writerow(entete)
        ecrivain.writerows(lignes)


def ecrire_mesures(sortie, mesures):
    """mesures_barres.csv (luminance) et mesures_canaux.csv (R, G, B par barre)."""
    temps = np.arange(len(mesures.luminance)) / mesures.fps
    ecrire_csv(
        sortie / "mesures_barres.csv",
        ["image", "temps_s"] + [f"b{i:02d}" for i in range(NB_BARRES)],
        ([i, f"{t:.4f}"] + [f"{v:.3f}" for v in ligne] for i, (t, ligne) in enumerate(zip(temps, mesures.luminance))),
    )
    ecrire_csv(
        sortie / "mesures_canaux.csv",
        ["image", "temps_s", "barre", "r", "g", "b"],
        (
            [i, f"{temps[i]:.4f}", f"b{j:02d}"] + [f"{v:.3f}" for v in mesures.canaux[i, j]]
            for i in range(len(temps))
            for j in range(NB_BARRES)
        ),
    )


def ecrire_flashs(sortie, evenements, fps):
    """flashs.csv : un événement par ligne (flashs et dérives)."""

    def ou_vide(valeur, decimales):
        return "" if valeur is None else f"{valeur:.{decimales}f}"

    lignes = [
        [
            numero,
            e.genre,
            e.debut,
            e.pic,
            e.fin,
            f"{e.pic / fps:.4f}",
            f"{e.duree_ms:.1f}",
            f"{e.hausse:.4f}",
            ou_vide(e.k, 4),
            ou_vide(e.err_mult, 5),
            ou_vide(e.d, 5),
            ou_vide(e.err_add, 5),
            int(e.utilisables.sum()),
            e.verdict,
        ]
        for numero, e in enumerate(evenements, 1)
    ]
    entete = [
        "numero",
        "genre",
        "image_debut",
        "image_pic",
        "image_fin",
        "temps_pic_s",
        "duree_ms",
        "hausse_mediane",
        "k",
        "erreur_mult",
        "d",
        "erreur_add",
        "barres_utilisees",
        "verdict",
    ]
    ecrire_csv(sortie / "flashs.csv", entete, lignes)


def ecrire_image_controle(chemin, mesures):
    """controle_zone.png : image médiane, zone en vert, 13 rectangles de mesure en rouge."""
    image = cv2.cvtColor(np.clip(mesures.mediane, 0, 255).astype(np.uint8), cv2.COLOR_GRAY2BGR)
    x0, y0, x1, y1 = mesures.zone
    cv2.rectangle(image, (x0, y0), (x1, y1), (0, 255, 0), 2)
    for i, (ya, yb, xa, xb) in enumerate(rects_dans_image(mesures.zone, mesures.retourne)):
        cv2.rectangle(image, (xa, ya), (xb, yb), (0, 0, 255), 1)
        cv2.putText(image, str(i), (xa + 2, yb - 4), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (0, 200, 255), 1)
    ok, tampon = cv2.imencode(".png", image)
    if ok:
        tampon.tofile(str(chemin))  # imwrite ne lit pas les chemins accentués sous Windows


def analyser_film(chemin, zone, sortie, seuil, parler):
    """Analyse complète d'un film de la mire : mesures, événements, fichiers de sortie. Renvoie (mesures, événements)."""
    parler(f"Film : {chemin}")
    mesures = mesurer_film(chemin, zone, parler)
    evenements = detecter_evenements(mesures, seuil)
    parler(
        f"Détection : seuil {fr(100 * seuil)} % ; aucune détection avant l'image {FENETRE_REF} (référence glissante)."
    )
    parler()
    for numero, evenement in enumerate((e for e in evenements if e.genre == "flash"), 1):
        decrire_flash(parler, numero, evenement, mesures.fps)
    bilan(parler, evenements)
    if sortie is not None:
        sortie.mkdir(parents=True, exist_ok=True)
        ecrire_mesures(sortie, mesures)
        ecrire_flashs(sortie, evenements, mesures.fps)
        ecrire_image_controle(sortie / "controle_zone.png", mesures)
        (sortie / "resume.txt").write_text("\n".join(parler.lignes) + "\n", encoding="utf-8-sig")
    return mesures, evenements


# --- mode exposition -------------------------------------------------------------------------------------------------


def nom_barre(i):
    """« b07 (96) » : numéro de barre et niveau de la mire."""
    return f"b{i:02d} ({NIVEAUX[i]})"


def probleme_cadre(niveaux):
    """Critère 3 : les niveaux croissent dans l'ordre de la mire, sans inversion de plus de 2 niveaux.

    S'y ajoute un contrôle de bon sens : de la barre 32 à la barre 160 les niveaux doivent monter d'au moins 10 (sinon
    toutes les barres sortent au même niveau : la zone ne couvre pas la mire).
    """
    if niveaux[9] - niveaux[4] < CROISSANCE_MIN:
        return [
            f"cadre mal posé : de {nom_barre(4)} à {nom_barre(9)} les niveaux ne montent que de "
            f"{fr(niveaux[9] - niveaux[4])} (minimum {fr(CROISSANCE_MIN, 0)}) ; la zone ne couvre pas la mire : "
            "refaire le cadrage ou donner --zone"
        ]
    for i in range(1, NB_BARRES):
        if niveaux[i] < niveaux[i - 1] - INVERSION_MAX:
            return [
                f"cadre mal posé : {nom_barre(i)} est plus sombre que {nom_barre(i - 1)} de "
                f"{fr(niveaux[i - 1] - niveaux[i])} niveaux (zone décalée ou barres non reconnues) ; refaire le cadrage "
                "ou donner --zone"
            ]
    return []


def probleme_sombre(niveaux):
    """Critères 1 et 2 côté sombre : barres pilotes sous 60, barres 8 et 16 trop près du noir de la barre 0."""
    raisons = [
        f"{nom_barre(i)} sort à {fr(niveaux[i])} (minimum {fr(PILOTE_MIN, 0)})"
        for i in PILOTES
        if niveaux[i] < PILOTE_MIN
    ]
    for i in (1, 2):
        if niveaux[i] < niveaux[0] + ECART_NOIR_MIN:
            raisons.append(
                f"{nom_barre(i)} n'est qu'à {fr_signe(niveaux[i] - niveaux[0])} niveaux du noir (minimum +{fr(ECART_NOIR_MIN, 0)}, "
                "sinon les flashs additifs ne seraient pas mesurables)"
            )
    if not raisons:
        return []
    return [
        "trop sombre : " + " ; ".join(raisons) + " : rendre l'image plus claire (exposition ou luminosité du téléphone)"
    ]


def probleme_clair(niveaux):
    """Critère 1 côté clair : barres pilotes au-dessus de 235 (192, 224 et 255 peuvent saturer)."""
    raisons = [
        f"{nom_barre(i)} sort à {fr(niveaux[i])} (maximum {fr(PILOTE_MAX, 0)})"
        for i in PILOTES
        if niveaux[i] > PILOTE_MAX
    ]
    if not raisons:
        return []
    return [
        "trop clair : " + " ; ".join(raisons) + " : rendre l'image plus sombre (exposition ou luminosité du téléphone)"
    ]


def probleme_verrou(relatifs):
    """Critère 4 : écart-type temporel relatif de chaque barre exploitable au plus 2 %."""
    if not np.nanmax(relatifs, initial=0.0) > VERROU_MAX:
        return []
    pire = int(np.nanargmax(relatifs))
    return [
        f"exposition non verrouillée : {nom_barre(pire)} varie de {fr(100 * relatifs[pire])} % (écart-type relatif, "
        f"maximum {fr(100 * VERROU_MAX, 0)} %) pendant le film : verrouiller l'exposition dans l'appli photo avant de filmer"
    ]


def ecarts_temporels(luminance):
    """Écart-type temporel de chaque barre, après un filtre médian de 9 images (un flash de 3 à 4 images n'est pas une dérive)."""
    if len(luminance) >= FILTRE_EXPOSITION:
        fenetres = np.lib.stride_tricks.sliding_window_view(luminance, FILTRE_EXPOSITION, axis=0)
        luminance = np.median(fenetres, axis=2)
    return luminance.std(axis=0)


def juger_exposition(niveaux, ecarts):
    """Problèmes d'exposition (liste de phrases qui disent quoi corriger ; vide = OK) et écarts relatifs par barre."""
    exploitable = (niveaux >= VERROU_NIVEAU_MIN) & (niveaux < NIVEAU_SATURE)
    relatifs = np.where(exploitable, ecarts / np.maximum(niveaux, 1e-9), np.nan)
    problemes = probleme_cadre(niveaux) + probleme_sombre(niveaux) + probleme_clair(niveaux) + probleme_verrou(relatifs)
    return problemes, relatifs


def tableau_exposition(parler, niveaux, ecarts, relatifs):
    """Une ligne par barre : niveau médian, écart-type, écart relatif."""
    parler("  barre  mire  niveau médian  écart-type  écart relatif")
    for i in range(NB_BARRES):
        relatif = fr(100 * relatifs[i]) + " %" if np.isfinite(relatifs[i]) else "-"
        parler(f"   b{i:02d}  {NIVEAUX[i]:>4}  {fr(niveaux[i]):>13}  {fr(ecarts[i], 2):>10}  {relatif:>13}")


def controler_exposition(chemin, zone, parler):
    """Mesure le film d'essai et juge l'exposition. Renvoie la liste des problèmes (vide = exposition OK)."""
    parler(f"Film d'essai : {chemin}")
    try:
        mesures = mesurer_film(chemin, zone, parler)
    except ErreurFilm:
        raise
    except ErreurMire as erreur:
        parler(f"Cadre non exploitable : {erreur}")
        return [f"cadre mal posé : {erreur}"]
    niveaux, ecarts = np.median(mesures.luminance, axis=0), ecarts_temporels(mesures.luminance)
    problemes, relatifs = juger_exposition(niveaux, ecarts)
    parler("Niveaux mesurés (médiane sur le film, 0 à 255) :")
    tableau_exposition(parler, niveaux, ecarts, relatifs)
    parler()
    parler("Verdict : exposition OK" if not problemes else "Verdict : à corriger : " + " | ".join(problemes))
    return problemes


def ecrire_exposition(sortie, parler):
    """Écrit exposition.txt (le texte imprimé) dans le dossier `--sortie`."""
    sortie.mkdir(parents=True, exist_ok=True)
    (sortie / "exposition.txt").write_text("\n".join(parler.lignes) + "\n", encoding="utf-8-sig")


# --- autotest : films synthétiques -----------------------------------------------------------------------------------

NIVEAU_FOND = 30  # fond gris sombre de la scène simulée (niveau de film à gain 1)
BRUIT = 1.5  # écart-type du bruit gaussien, en niveaux


@dataclass
class Scene:
    """La mire vue par la caméra simulée : lumière linéaire de la dalle (alpha appliqué), alpha, fond, boîte vraie."""

    dalle: np.ndarray
    alpha: np.ndarray
    fond: np.ndarray
    boite: tuple[int, int, int, int]


def mire_dalle():
    """La mire telle qu'affichée sur la dalle 1024x600 : 13 barres (la dernière absorbe le reste) et le carré blanc 48x48."""
    image = np.zeros((HAUTEUR_DALLE, LARGEUR_DALLE), np.uint8)
    for i, niveau in enumerate(NIVEAUX):
        fin = (i + 1) * LARGEUR_BARRE if i < NB_BARRES - 1 else LARGEUR_DALLE
        image[:, i * LARGEUR_BARRE : fin] = niveau
    image[:48, :48] = 255
    return image


def construire_scene(largeur, hauteur):
    """Mire en perspective douce (quelques pixels de fuite) sur les 3/4 de la largeur de l'image, fond gris sombre."""
    lumiere = lineaire(mire_dalle()).astype(np.float32)
    pl = 0.75 * largeur
    ph = pl * HAUTEUR_DALLE / LARGEUR_DALLE
    x0, y0 = (largeur - pl) / 2, (hauteur - ph) / 2
    x1, y1, s = x0 + pl, y0 + ph, largeur / 430
    arrivee = np.float32([[x0 + s, y0 + s], [x1, y0 - s], [x1 - s, y1], [x0, y1 - s]])
    depart = np.float32([[0, 0], [LARGEUR_DALLE, 0], [LARGEUR_DALLE, HAUTEUR_DALLE], [0, HAUTEUR_DALLE]])
    matrice = cv2.getPerspectiveTransform(depart, arrivee)
    dalle = cv2.warpPerspective(lumiere, matrice, (largeur, hauteur))
    alpha = cv2.warpPerspective(np.ones_like(lumiere), matrice, (largeur, hauteur))
    fond = np.float32(lineaire(NIVEAU_FOND)) * (1 - alpha)
    ys, xs = np.nonzero(alpha > 0.5)
    return Scene(dalle, alpha, fond, (int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1))


def image_synthetique(scene, gain, k, d, rng):
    """Une image grise 8 bits : lumière linéaire (dalle x k + fond) x gain + d sur la dalle, gamma 2,2, bruit gaussien."""
    lumiere = (scene.dalle * k + scene.fond) * gain + scene.alpha * d
    niveau = 255.0 * cv2.pow(lumiere, 1.0 / GAMMA)
    niveau += rng.standard_normal(niveau.shape, dtype=np.float32) * BRUIT
    return np.clip(niveau + 0.5, 0, 255).astype(np.uint8)


class Ecrivain:
    """Écrit un film mp4 d'images grises : ffmpeg (x264, plage complète, niveaux exacts) s'il existe, sinon OpenCV (mp4v)."""

    def __init__(self, chemin, largeur, hauteur, fps):
        self.processus = None
        self.video = None
        ffmpeg = shutil.which("ffmpeg")
        if ffmpeg:
            commande = [
                ffmpeg,
                "-y",
                "-loglevel",
                "error",
                "-f",
                "rawvideo",
                "-pix_fmt",
                "gray",
                "-s",
                f"{largeur}x{hauteur}",
                "-r",
                str(fps),
                "-i",
                "-",
                "-c:v",
                "libx264",
                "-crf",
                "16",
                "-pix_fmt",
                "yuvj420p",
                str(chemin),
            ]
            self.processus = subprocess.Popen(commande, stdin=subprocess.PIPE)
        else:
            self.video = cv2.VideoWriter(str(chemin), cv2.VideoWriter_fourcc(*"mp4v"), fps, (largeur, hauteur))

    def ecrire(self, gris):
        if self.processus:
            self.processus.stdin.write(np.ascontiguousarray(gris).tobytes())
        else:
            self.video.write(cv2.cvtColor(gris, cv2.COLOR_GRAY2BGR))

    def fermer(self):
        if self.processus:
            self.processus.stdin.close()
            self.processus.wait()
        else:
            self.video.release()


def fabriquer_film(sorties, scene, duree_s, gain_de, flashs, graine, fps=60):
    """Écrit le même film dans chaque fichier de `sorties` {chemin: retourné de 180 degrés ?}.

    `gain_de(t)` : gain d'exposition (lumière linéaire) à l'instant t ; `flashs` : liste (t_debut_s, images, k, d).
    """
    hauteur, largeur = scene.alpha.shape
    rng = np.random.default_rng(graine)
    ecrivains = {Ecrivain(chemin, largeur, hauteur, fps): retourne for chemin, retourne in sorties.items()}
    fenetres = {}
    for t_debut, images, k, d in flashs:
        debut = round(t_debut * fps)
        fenetres.update({n: (k, d) for n in range(debut, debut + images)})
    try:
        for numero in range(round(duree_s * fps)):
            k, d = fenetres.get(numero, (1.0, 0.0))
            gris = image_synthetique(scene, gain_de(numero / fps), k, d, rng)
            for ecrivain, retourne in ecrivains.items():
                ecrivain.ecrire(np.ascontiguousarray(gris[::-1, ::-1]) if retourne else gris)
    finally:
        for ecrivain in ecrivains:
            ecrivain.fermer()


def gain_principal(t):
    """Film principal : défilement de ±1 %, dérive de 6 % (niveaux) de 13 à 15 s, marche de 12 % à 26 s, montée de 50 %
    de 27,5 à 29,5 s ; tout ce qui monte reste en haut."""
    gain = 1.2 * (1 + 0.01 * math.sin(2 * math.pi * t / 9))
    gain *= 1.06 ** (GAMMA * min(max((t - 13) / 2, 0.0), 1.0))
    gain *= 1.12**GAMMA if t >= 26 else 1.0
    return gain * 1.5 ** (GAMMA * min(max((t - 27.5) / 2, 0.0), 1.0))


FLASHS_PRINCIPAUX = [  # (t_debut_s, images, k, d)
    (3.0, 4, 1.6, 0.0),
    (6.5, 4, 1.0, 0.05),
    (10.0, 4, 1.6, 0.0),
    (18.0, 4, 1.0, 0.05),
    (22.0, 4, 1.6, 0.0),
]
VERDICTS_ATTENDUS = [
    "multiplicatif (rétroéclairage)",
    "additif (dalle)",
    "multiplicatif (rétroéclairage)",
    "additif (dalle)",
    "multiplicatif (rétroéclairage)",
]


class Controles:
    """Compte les contrôles de l'autotest et garde le détail des écarts."""

    def __init__(self):
        self.total = 0
        self.ecarts = []

    def verifier(self, condition, message):
        self.total += 1
        if not condition:
            self.ecarts.append(message)


def controler_flashs(controles, nom, mesures, evenements, boite, largeur_image, hauteur_image, retourne_attendu):
    """Vérifie un film principal : cadre, orientation, nombre de flashs, verdicts, instants, k et d."""
    fps = mesures.fps
    if retourne_attendu:
        boite = (largeur_image - boite[2], hauteur_image - boite[3], largeur_image - boite[0], hauteur_image - boite[1])
    tolerance = 0.015 * largeur_image
    ecart_cadre = max(abs(a - b) for a, b in zip(mesures.zone, boite))
    controles.verifier(
        ecart_cadre <= tolerance, f"{nom} : cadre détecté {mesures.zone}, attendu {boite} (écart {ecart_cadre} px)"
    )
    controles.verifier(
        mesures.retourne == retourne_attendu, f"{nom} : orientation lue {mesures.retourne}, attendue {retourne_attendu}"
    )
    flashs = [e for e in evenements if e.genre == "flash"]
    derives = [e for e in evenements if e.genre == "derive"]
    controles.verifier(
        len(flashs) == 5, f"{nom} : {len(flashs)} flash(s) détecté(s), attendus 5 (la dérive lente a-t-elle compté ?)"
    )
    for numero, (e, attendu, verdict) in enumerate(zip(flashs, FLASHS_PRINCIPAUX, VERDICTS_ATTENDUS), 1):
        controler_un_flash(controles, nom, numero, e, attendu, verdict, fps)
    controles.verifier(
        any(abs(e.debut / fps - 26.0) < 1.0 for e in derives),
        f"{nom} : la marche d'exposition de 26 s n'est pas classée « dérive »",
    )
    controles.verifier(
        not any(12.0 < e.debut / fps < 16.0 for e in evenements),
        f"{nom} : la dérive lente de 13 à 15 s a produit un événement",
    )
    controles.verifier(
        any(27.0 < e.debut / fps < 29.5 and "400 ms" in e.verdict for e in derives),
        f"{nom} : la montée de 27,5 à 29,5 s n'est pas classée « dérive » pour sa durée (plus de 400 ms)",
    )


def controler_un_flash(controles, nom, numero, evenement, attendu, verdict, fps):
    """Instant, durée, verdict et ordre de grandeur de k (ou de d) d'un flash du film principal."""
    t_debut, images, k, d = attendu
    controles.verifier(
        abs(evenement.pic - round(t_debut * fps) - 1.5) <= 3,
        f"{nom} flash {numero} : pic à l'image {evenement.pic}, attendu vers {round(t_debut * fps) + 2}",
    )
    controles.verifier(
        3 <= round(evenement.duree_ms * fps / 1000) <= 5, f"{nom} flash {numero} : durée {fr(evenement.duree_ms)} ms"
    )
    controles.verifier(
        evenement.verdict == verdict, f"{nom} flash {numero} : verdict « {evenement.verdict} », attendu « {verdict} »"
    )
    if evenement.k is not None and k > 1:
        controles.verifier(1.45 <= evenement.k <= 1.75, f"{nom} flash {numero} : k = {fr(evenement.k, 3)}, attendu 1,6")
    if evenement.d is not None and d > 0:
        controles.verifier(
            0.04 <= evenement.d <= 0.06, f"{nom} flash {numero} : d = {fr(evenement.d, 4)}, attendu 0,05"
        )


def controler_fichiers(controles, sortie, nombre_images):
    """Les fichiers de sortie existent et le CSV des barres a une ligne par image."""
    for nom in ("mesures_barres.csv", "mesures_canaux.csv", "flashs.csv", "resume.txt", "controle_zone.png"):
        controles.verifier((sortie / nom).is_file(), f"fichier de sortie manquant : {nom}")
    lignes = (sortie / "mesures_barres.csv").read_text(encoding="utf-8").splitlines()
    controles.verifier(
        len(lignes) == nombre_images + 1, f"mesures_barres.csv : {len(lignes)} lignes pour {nombre_images} images"
    )


def autotest_flashs(controles, dossier):
    """Film principal (30 s, 1280x720) à l'endroit et retourné de 180 degrés, plus un essai avec --zone."""
    scene = construire_scene(1280, 720)
    films = {dossier / "principal.mp4": False, dossier / "principal_retourne.mp4": True}
    fabriquer_film(films, scene, 30.0, gain_principal, FLASHS_PRINCIPAUX, graine=1)
    verdicts = {}
    for chemin, retourne in films.items():
        sortie = dossier / ("sortie_" + chemin.stem)
        mesures, evenements = analyser_film(chemin, None, sortie, SEUIL_DEFAUT, Rapport(silencieux=True))
        controler_flashs(controles, chemin.stem, mesures, evenements, scene.boite, 1280, 720, retourne)
        controler_fichiers(controles, sortie, len(mesures.luminance))
        verdicts[retourne] = [e.verdict for e in evenements if e.genre == "flash"]
    controles.verifier(
        verdicts[False] == verdicts[True],
        "les verdicts des flashs diffèrent entre le film à l'endroit et le film retourné",
    )
    zone = (1280 - scene.boite[2], 720 - scene.boite[3], 1280 - scene.boite[0], 720 - scene.boite[1])
    _, evenements = analyser_film(
        dossier / "principal_retourne.mp4", zone, None, SEUIL_DEFAUT, Rapport(silencieux=True)
    )
    controles.verifier(
        sum(e.genre == "flash" for e in evenements) == 5,
        "--zone explicite sur le film retourné : mauvais nombre de flashs",
    )


def lancer_main(arguments):
    """Appelle main() en capturant ce qu'il imprime ; renvoie (code de sortie, texte imprimé)."""
    sortie = io.StringIO()
    with contextlib.redirect_stdout(sortie):
        code = main(arguments)
    return code, sortie.getvalue()


def autotest_exposition(controles, dossier):
    """Trois films d'essai de 10 s (640x360) par `--exposition` : un correct qui doit passer, un sombre et un qui dérive."""
    scene = construire_scene(640, 360)
    cas = {
        "correct": lambda t: 1.4 * (1 + 0.01 * math.sin(2 * math.pi * t / 4)),
        "sombre": lambda t: 0.15,
        "derive": lambda t: 1.4 * (1 + 0.15 * t / 10) ** GAMMA,
    }
    flash_isole = [(5.0, 4, 1.6, 0.0)]  # un flash de 4 images dans le film correct : pas une exposition qui bouge
    for nom, gain in cas.items():
        chemin = dossier / f"exposition_{nom}.mp4"
        fabriquer_film({chemin: False}, scene, 10.0, gain, flash_isole if nom == "correct" else [], graine=2)
        code, texte = lancer_main(["--exposition", str(chemin)])
        verdict = next((ligne for ligne in texte.splitlines() if ligne.startswith("Verdict")), "pas de verdict")
        if nom == "correct":
            controles.verifier(code == 0 and "exposition OK" in verdict, f"film correct : code {code}, {verdict}")
        else:
            attendu = "trop sombre" if nom == "sombre" else "non verrouillée"
            controles.verifier(
                code == 1 and attendu in verdict, f"film {nom} : code {code}, « {attendu} » absent : {verdict}"
            )
        if nom == "derive":
            controles.verifier("trop sombre" not in verdict and "trop clair" not in verdict, f"film derive : {verdict}")


def autotest_depart(controles, dossier):
    """Film de 6 s qui commence par un flash (ignoré : pas de référence) puis en a un à 3 s ; film trop court refusé."""
    scene = construire_scene(640, 360)
    chemin = dossier / "depart_flash.mp4"
    fabriquer_film({chemin: False}, scene, 6.0, lambda t: 1.2, [(0.0, 4, 1.6, 0.0), (3.0, 4, 1.6, 0.0)], graine=3)
    _, evenements = analyser_film(chemin, None, None, SEUIL_DEFAUT, Rapport(silencieux=True))
    flashs = [e for e in evenements if e.genre == "flash"]
    controles.verifier(
        len(flashs) == 1 and abs(flashs[0].debut - 180) <= 1,
        f"film qui commence par un flash : {[(e.genre, e.debut) for e in evenements]}, attendu un seul flash vers l'image 180",
    )
    court = dossier / "court.mp4"
    fabriquer_film({court: False}, scene, 0.4, lambda t: 1.2, [], graine=4)
    try:
        analyser_film(court, None, None, SEUIL_DEFAUT, Rapport(silencieux=True))
        controles.verifier(False, "un film de 24 images devrait être refusé (trop court)")
    except ErreurMire:
        controles.verifier(True, "")


def autotest_outils(controles):
    """Contrôles sans film : lecture de --zone, ordre des barres, verdicts des modèles."""
    controles.verifier(lire_zone("10,20,300,400") == (10, 20, 300, 400), "lire_zone : lecture de x0,y0,x1,y1")
    for mauvais in ("1,2,3", "a,b,c,d", "5,5,2,9"):
        try:
            lire_zone(mauvais)
            controles.verifier(False, f"lire_zone devrait refuser « {mauvais} »")
        except ErreurMire:
            controles.verifier(True, "")
    montant = np.array(NIVEAUX, dtype=float)
    controles.verifier(sens_des_barres(montant) is False, "sens_des_barres : niveaux croissants non reconnus")
    controles.verifier(sens_des_barres(montant[::-1]) is True, "sens_des_barres : niveaux décroissants non reconnus")
    try:
        sens_des_barres(montant[[0, 12, 1, 11, 2, 10, 3, 9, 4, 8, 5, 7, 6]])
        controles.verifier(False, "sens_des_barres devrait refuser un désordre")
    except ErreurMire:
        controles.verifier(True, "")
    controles.verifier(
        verdict_modeles(0.01, 0.5) == "multiplicatif (rétroéclairage)", "verdict_modeles : multiplicatif"
    )
    controles.verifier(verdict_modeles(0.5, 0.01) == "additif (dalle)", "verdict_modeles : additif")
    controles.verifier(verdict_modeles(0.1, 0.15) == "indéterminé", "verdict_modeles : indéterminé")


def autotest():
    """Lance tous les contrôles ; code de sortie 0 si tout passe, 1 sinon (détail des écarts imprimé)."""
    controles = Controles()
    autotest_outils(controles)
    with tempfile.TemporaryDirectory(prefix="analyser_mire_") as dossier:
        racine = Path(dossier)
        print(f"Autotest : films synthétiques dans {racine} (supprimés à la fin ; quelques minutes).")
        autotest_flashs(controles, racine)
        autotest_exposition(controles, racine)
        autotest_depart(controles, racine)
    if controles.ecarts:
        print(f"AUTOTEST ÉCHEC : {len(controles.ecarts)} écart(s) sur {controles.total} contrôles")
        for ecart in controles.ecarts:
            print(f"  - {ecart}")
        return 1
    print(f"AUTOTEST OK : {controles.total} contrôles passés")
    return 0


# --- ligne de commande -----------------------------------------------------------------------------------------------


def lire_arguments(argv):
    """Analyse la ligne de commande ; un seul des trois modes à la fois."""
    parseur = argparse.ArgumentParser(
        description="Analyse d'un film de la mire de gris (flashs de l'écran), voir le docstring du module.",
    )
    parseur.add_argument("film", nargs="?", help="film à analyser (mode flashs)")
    parseur.add_argument("--zone", help="cadre de la dalle dans l'image lue : x0,y0,x1,y1 (x1 et y1 exclus)")
    parseur.add_argument("--sortie", help="dossier des fichiers de sortie (défaut : <film>_analyse à côté du film)")
    parseur.add_argument("--seuil", type=float, default=SEUIL_DEFAUT, help="hausse relative médiane d'un flash (0.04)")
    parseur.add_argument("--exposition", metavar="FILM", help="juge l'exposition d'un film d'essai de 10 s")
    parseur.add_argument("--autotest", action="store_true", help="autotest sur films synthétiques")
    args = parseur.parse_args(argv)
    if sum(bool(m) for m in (args.film, args.exposition, args.autotest)) != 1:
        parseur.error("donner un film, ou --exposition FILM, ou --autotest (un seul à la fois)")
    if args.seuil <= 0:
        parseur.error("--seuil doit être positif")
    return args


def commande_flashs(args):
    """Mode flashs : renvoie le code de sortie."""
    chemin = Path(args.film)
    sortie = Path(args.sortie) if args.sortie else chemin.with_name(chemin.stem + "_analyse")
    zone = lire_zone(args.zone) if args.zone else None
    analyser_film(chemin, zone, sortie, args.seuil, Rapport())
    print(f"Fichiers écrits dans {sortie}")
    return 0


def commande_exposition(args):
    """Mode exposition : 0 si l'exposition convient, 1 sinon."""
    zone = lire_zone(args.zone) if args.zone else None
    parler = Rapport()
    problemes = controler_exposition(Path(args.exposition), zone, parler)
    if args.sortie:
        ecrire_exposition(Path(args.sortie), parler)
    return 1 if problemes else 0


def main(argv=None):
    """Point d'entrée ; 0 = bon, 1 = autotest en échec ou exposition à corriger, 2 = erreur d'utilisation ou de film."""
    for flux in (sys.stdout, sys.stderr):
        if hasattr(flux, "reconfigure"):  # accents lisibles même redirigé (comme les autres outils du dépôt)
            flux.reconfigure(encoding="utf-8", errors="replace")
    args = lire_arguments(argv)
    try:
        if args.autotest:
            return autotest()
        return commande_exposition(args) if args.exposition else commande_flashs(args)
    except ErreurMire as erreur:
        print(f"ERREUR : {erreur}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
