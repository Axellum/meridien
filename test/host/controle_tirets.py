"""Contrôle croisé : aucun tiret à l'écran (ADR-0045, ADR-0048), lancé par lancer.py après les tests C++ (rien à compiler).

Décision du 20/12/2026, la même que pour la carte Vigie de Home Assistant et l'appli : à l'accueil, une valeur inconnue est
MASQUÉE (ni « — » ni « – »), aucun tiret ne sépare deux chiffres (la rafale suit la vitesse dans sa pastille), et la barre
min-max des jours n'est plus dessinée. Le tiret revenait à chaque retouche : ce contrôle le refuse dans les fichiers de l'accueil,
de ses frises et des pages qu'elles ouvrent (72 heures, 14 jours, la fenêtre d'un jour).

Il lit le code SANS ses commentaires (qui citent « — » pour expliquer) et refuse :
  1. dans une chaîne : le tiret cadratin « — » (U+2014), le demi-cadratin « – » (U+2013) et leurs cousins U+2012 et U+2015,
     écrits tels quels, en octets UTF-8 (\\xE2\\x80\\x93) ou en \\u2013 ; deux traits d'union de suite (« --:-- ») ; un trait
     d'union seul (« - ») ailleurs que dans le signe d'une température négative (`x < 0 ? "-" : ""`) ;
  2. dans le code : le nom `TIRET` (l'ancienne constante « — » des valeurs inconnues) ;
  3. dans le code de l'accueil : `.valeur` lu sur une tuile de ecran/grandeurs.hpp autrement que par `t.connue ? t.valeur : ""`.
Le signe moins « − » (U+2212) d'une température n'est pas un tiret.

Le 21/12/2026 (ADR-0048, comme la carte Vigie de Home Assistant), la page « Détails », l'écran des réglages et l'écran « Bonjour »
suivent la même règle : leurs fichiers (AUTRES_PAGES) passent les contrôles 1 et 2. Le contrôle 3 n'y sert pas : une tuile
inconnue de la page « Détails » est vide à la source (ecran/grandeurs.hpp, couvert par 1 et 2), et `.valeur` y désigne aussi la
police des chiffres.

Pas concernés, volontairement : la fenêtre « 14–22 h » d'une alerte (`formater_fenetre`, ecran/accueil.hpp : un intervalle, pas
une valeur inconnue) et la page de la mer, que personne n'a encore revue.

Code de sortie non nul = un contrôle a échoué. Utilisable seul : python test/host/controle_tirets.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parents[2]

# Les fichiers de l'accueil : l'écran principal (accueil B et disposition « horloge »), ses frises, les pages qu'elles ouvrent,
# et le noyau pur qui en compose les textes. Un motif qui ne trouve plus rien fait échouer le contrôle (un fichier renommé
# sortirait sinon de la liste sans bruit).
MOTIFS = [
    "main/ecran_principal.*",
    "main/textes_principal.h",
    "main/ui_principal*.cpp",
    "main/ui_principal*.h",
    "main/ui_frises.*",
    "main/ui_ciel72*.*",
    "main/ui_jours14*.*",
    "main/ui_jour.*",
    "main/ui_jour_ouvrir.cpp",
    "components/core/include/ecran/accueil*.hpp",
    "components/core/include/ecran/ciel_*.hpp",
    "components/core/include/ecran/courbe_jours.hpp",
    "components/core/include/ecran/frises_*.hpp",
    "components/core/include/ecran/visuel_ciel72*.hpp",
    "components/core/include/ecran/visuel_frises.hpp",
    "components/core/include/ecran/visuel_jour.hpp",
]

# Les autres pages (ADR-0048) : la page « Détails », l'écran des réglages et l'écran « Bonjour », avec le noyau qui compose leurs
# textes. Contrôles 1 et 2 seulement (voir plus haut).
AUTRES_PAGES = [
    "main/ui_details*.cpp",
    "components/core/include/ecran/grandeurs.hpp",
    "main/ui_reglages*.cpp",
    "main/ui_reglages*.h",
    "components/core/include/ecran/registre_reglages.hpp",
    "components/core/include/ecran/ecrans_reglages.hpp",
    "main/ui_bonjour.cpp",
]

# Les fonctions dont les chaînes ne sont pas lues : (fichier, début de la définition). Le corps va jusqu'à la première ligne
# « } » en colonne 0.
EXCEPTIONS = {
    "components/core/include/ecran/accueil.hpp": ["constexpr std::size_t formater_fenetre("],  # « 14–22 h » d'une alerte
}

TIRETS = {"\u2012": "U+2012", "\u2013": "« – » (U+2013)", "\u2014": "« — » (U+2014)", "\u2015": "U+2015"}
ECHAPPES = re.compile(r"\\x[eE]2\\x80\\x9[2-5]|\\u201[2-5]|\\U0000201[2-5]")
SIGNE_MOINS = re.compile(r"<\s*0\s*\?\s*$")  # `temp_dix < 0 ? "-" : ""` : le code juste avant la chaîne
VALEUR_LUE = re.compile(r"\.valeur\b")
VALEUR_MASQUEE = re.compile(r"(\w+)\.connue\s*\?\s*\1\.valeur\s*:\s*\"\"")


def decouper(texte: str) -> tuple[str, list[tuple[int, int, str]]]:
    """Sépare un source C/C++ en (code sans commentaires ni chaînes, [(ligne, colonne dans `code`, contenu brut d'une chaîne)]).

    Les commentaires deviennent des espaces (les numéros de ligne restent justes), chaque chaîne devient `""` dans le code.
    Le contenu est gardé tel qu'il est écrit (« \\xE2\\x80\\x94 » reste écrit ainsi). Les chaînes brutes R"d(...)d" sont lues.
    """
    code: list[str] = []
    chaines: list[tuple[int, int, str]] = []
    i, n, ligne = 0, len(texte), 1
    longueur = 0  # longueur de `code` déjà écrite

    def ecrire(s: str) -> None:
        nonlocal longueur
        code.append(s)
        longueur += len(s)

    while i < n:
        if texte.startswith("//", i):
            j = texte.find("\n", i)
            i = n if j < 0 else j
            continue
        if texte.startswith("/*", i):
            j = texte.find("*/", i + 2)
            j = n if j < 0 else j + 2
            sauts = texte.count("\n", i, j)
            ecrire("\n" * sauts if sauts else " ")
            ligne += sauts
            i = j
            continue
        c = texte[i]
        if c == '"' and i > 0 and texte[i - 1] == "R":
            fin_delim = texte.find("(", i)
            delim = texte[i + 1:fin_delim]
            fin = texte.find(")" + delim + '"', fin_delim)
            fin = n if fin < 0 else fin
            chaines.append((ligne, longueur, texte[fin_delim + 1:fin]))
            ligne += texte.count("\n", i, fin)
            ecrire('""')
            i = fin + len(delim) + 2
            continue
        if c in "\"'":
            j = i + 1
            while j < n and texte[j] != c and texte[j] != "\n":
                j += 2 if texte[j] == "\\" else 1
            if c == '"':
                chaines.append((ligne, longueur, texte[i + 1:j]))
                ecrire('""')
            else:
                ecrire("''")
            i = j + 1
            continue
        if c == "\n":
            ligne += 1
        ecrire(c)
        i += 1
    return "".join(code), chaines


def plages_exceptees(texte: str, debuts: list[str]) -> list[tuple[int, int]]:
    """Les lignes [première, dernière] des fonctions exceptées, ou une plage vide si la définition a disparu."""
    plages = []
    for debut in debuts:
        k = texte.find(debut)
        if k < 0:
            plages.append((0, -1))
            continue
        fin = texte.find("\n}\n", k)
        fin = len(texte) if fin < 0 else fin + 2
        plages.append((texte.count("\n", 0, k) + 1, texte.count("\n", 0, fin) + 1))
    return plages


def defauts(nom: str, texte: str, tuiles: bool = True) -> list[str]:
    """Les tirets trouvés dans le source `texte` (nom affiché : `nom`), un message par défaut. `tuiles` : avec le contrôle 3."""
    code, chaines = decouper(texte)
    plages = plages_exceptees(texte, EXCEPTIONS.get(nom, []))
    lignes_code = code.split("\n")
    trouves = []
    for ligne, colonne, contenu in chaines:
        if any(a <= ligne <= b for a, b in plages):
            continue
        quoi = [TIRETS[c] for c in TIRETS if c in contenu]
        quoi += [f"« {m} »" for m in ECHAPPES.findall(contenu)]
        if "--" in contenu:
            quoi.append("« -- »")
        if contenu.strip() == "-" and not SIGNE_MOINS.search(code[max(0, colonne - 40):colonne]):
            quoi.append("« - » seul, hors du signe d'une température")
        if quoi:
            trouves.append(f'{nom}:{ligne} : "{contenu}" contient {", ".join(quoi)}')
    for k, texte_ligne in enumerate(lignes_code, start=1):
        if re.search(r"\bTIRET\b", texte_ligne):
            trouves.append(f"{nom}:{k} : le nom TIRET (une valeur inconnue est masquée, ADR-0045)")
        if tuiles and VALEUR_LUE.search(texte_ligne) and len(VALEUR_LUE.findall(texte_ligne)) != len(VALEUR_MASQUEE.findall(texte_ligne)):
            trouves.append(f"{nom}:{k} : `.valeur` d'une tuile lue sans `t.connue ? t.valeur : \"\"` (inconnue, elle vaut « — »)")
    return trouves


def fichiers(motifs: list[str] | None = None) -> tuple[list[Path], list[str]]:
    """Les fichiers des `motifs` (par défaut ceux de l'accueil, avec les exceptions), sans doublon, triés, et les motifs qui ne
    trouvent rien."""
    trouves: set[Path] = set()
    vides = []
    for motif in MOTIFS if motifs is None else motifs:
        liste = [p for p in RACINE.glob(motif) if p.is_file()]
        if not liste:
            vides.append(motif)
        trouves.update(liste)
    if motifs is None:
        for nom in EXCEPTIONS:
            trouves.add(RACINE / nom)
    return sorted(trouves), vides


def autotest() -> list[str]:
    """Le contrôle sur de petits sources écrits pour lui : ce qu'il doit trouver, et ce qu'il doit laisser."""
    cas = [
        ('snprintf(raf, n, "\\xE2\\x80\\x93%d", r);', 1),
        ('const char *s = "\u2014";', 1),
        ('const char *s = "\\u2013";', 1),
        ('const char *h = "--:--";', 1),
        ('f(x == 0 ? "-" : "");', 1),
        ("constexpr const char *TIRET = nullptr;", 1),
        ('valeur_unite(pc, tv.valeur, "");', 1),
        ('// « — » dans un commentaire\nint a = 1; /* « – » */', 0),
        ('snprintf(s, n, "%s%d", t < 0 ? "-" : "", a);', 0),
        ('valeur_unite(pc, tv.connue ? tv.valeur : "", "");', 0),
        ('snprintf(s, n, "\u22123\u00b0");', 0),  # le signe moins U+2212
        ('const char *r = R"(a\u2014b)";', 1),
    ]
    # Hors de l'accueil (contrôle 3 éteint) : les tirets et le nom TIRET restent refusés, la police `polices.valeur` passe.
    cas_autres = [
        ('std::snprintf(s, n, "%s", t[0] ? t : "\u2014");', 1),
        ('constexpr const char *kHeureAbsente = "-- h --";', 1),
        ("copier(t.valeur, TIRET);", 1),
        ("dz::texte(pc, polices.valeur, tu.valeur, x, y);", 0),
    ]
    erreurs = []
    for (source, attendu), tuiles in [(c, True) for c in cas] + [(c, False) for c in cas_autres]:
        obtenu = len(defauts("autotest", source, tuiles))
        if obtenu != attendu:
            erreurs.append(f"autotest : {source!r} donne {obtenu} défaut(s), {attendu} attendu(s)")
    return erreurs


def controle_tirets() -> int:
    """Retourne le nombre de contrôles en échec (0 = tout passe) ; affiche ce qui a été vérifié."""
    print("\ncontrole_tirets.py :")
    echecs = 0
    erreurs = autotest()
    if erreurs:
        print("  ECHEC   le contrôle lui-même :\n    " + "\n    ".join(erreurs))
        return 1
    liste, vides = fichiers()
    autres, vides_autres = fichiers(AUTRES_PAGES)
    if vides or vides_autres:
        print("  ECHEC   motifs sans fichier (renommé ? à corriger dans MOTIFS ou AUTRES_PAGES) : " + ", ".join(vides + vides_autres))
        echecs += 1
    trouves = []
    for p in autres:
        if p not in liste:
            trouves += defauts(p.relative_to(RACINE).as_posix(), p.read_text(encoding="utf-8"), tuiles=False)
    for p in liste:
        if not p.exists():
            trouves.append(f"{p.relative_to(RACINE).as_posix()} : fichier des exceptions introuvable")
            continue
        nom = p.relative_to(RACINE).as_posix()
        texte = p.read_text(encoding="utf-8")
        trouves += defauts(nom, texte)
        for (a, b), debut in zip(plages_exceptees(texte, EXCEPTIONS.get(nom, [])), EXCEPTIONS.get(nom, [])):
            if b < a:
                trouves.append(f"{nom} : exception « {debut} » introuvable (à corriger dans EXCEPTIONS)")
    if trouves:
        print(f"  ECHEC   {len(trouves)} tiret(s) à l'écran (ADR-0045, ADR-0048 : une valeur inconnue est masquée) :\n    "
              + "\n    ".join(trouves))
        echecs += 1
    else:
        print(f"  ok      aucun tiret dans {len(liste)} fichiers de l'accueil et {len(set(autres) - set(liste))} des autres pages "
              f"(autotest : 16 cas)")
    return echecs


if __name__ == "__main__":
    sys.exit(1 if controle_tirets() else 0)
