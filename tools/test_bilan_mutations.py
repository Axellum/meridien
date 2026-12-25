#!/usr/bin/env python3
"""Essais de tools/bilan_mutations.py : faux journaux, fausse commande gh. Ni réseau, ni compilateur."""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bilan_mutations import LIGNES_MAX, TITRE, bilan, publier, texte_du_bilan  # noqa: E402

SAIN = "--tranche 1/2 : 1 fichier(s)\n[ 1] détectée par un_test : la fonction n'existe pas\n\n2 mutations, 0 problème(s)\n"
CARTE = "\n3 mutations de la couche carte 7B, 0 problème(s)\n"


def juger(journaux, tranches=1, noyau="success", horloge="success", attendues=2):
    """Le bilan d'un dépôt à `attendues` mutations du noyau et trois de la carte 7B."""
    return bilan(journaux, tranches, noyau, horloge, attendues, 3)


class FauxGh:
    """Se souvient des commandes reçues. Comme le vrai, `issue list` ne rend que les issues de l'auteur demandé."""

    def __init__(self, *issues):
        self.issues, self.appels = list(issues), []

    def __call__(self, *arguments):
        self.appels.append(arguments)
        if arguments[1] != "list":
            return "https://exemple/issues/7\n"
        auteur = arguments[arguments.index("--author") + 1]
        return json.dumps([{"number": i["number"], "title": i["title"]} for i in self.issues if i["auteur"] == auteur])

    def verbes(self):
        return [a[1] for a in self.appels]


def essais():
    yield "tout vert", juger({1: SAIN, 2: SAIN + CARTE}, 2, attendues=4) == (True, [])

    yield "journal perdu", juger({1: SAIN + CARTE}, 2, attendues=4) == (False, ["tranche 2 : aucun journal", "2 mutations essayées sur 4"])

    vert, points = juger({1: SAIN + CARTE, 2: "[ 1] détectée par un_test : x\n"}, 2, attendues=4)
    yield "tranche coupée", not vert and "tranche 2 : pas finie (arrêtée avant sa ligne finale)" in points

    yield "mutation oubliée par le découpage", juger({1: SAIN + CARTE}, attendues=5) == (False, ["2 mutations essayées sur 5"])

    carte_absente = (False, ["carte 7B : 0 mutations essayées sur 3, dans 0 tranche(s) au lieu d'une"])
    yield "carte 7B jamais commencée", juger({1: SAIN}) == carte_absente
    yield "carte 7B coupée", juger({1: SAIN + "[7B  1] détectée par t : x\n[7B  2] détectée par t : x\n"}) == carte_absente
    yield "carte 7B incomplète", not juger({1: SAIN + CARTE.replace("3 mut", "2 mut")})[0]
    yield "carte 7B en double", not juger({1: SAIN + CARTE, 2: SAIN + CARTE}, 2, attendues=4)[0]

    for defaut in ("[12] NON DÉTECTÉE : le `gel` est perdu  (test_a.cpp)", "[ 3] MUTATION INAPPLICABLE (0 occurrence(s) de son texte) : x",
                   "[ 3] DÉTECTÉE PAR AUTRE CHOSE (le test t n'est pas en cause) : x", "[ 3] NON ÉVALUABLE en mode « syntaxe » : x",
                   "[ 3] COMPILATEUR EN ÉCHEC (code 254, aucune erreur dans le code) : x"):
        attendu = (False, [f"tranche 1 : `{defaut.replace('`', ' ')}`"])
        yield defaut[:24], juger({1: f"{defaut}\n\n2 mutations, 1 problème(s)\n{CARTE}"}) == attendu

    defaut = "[7B  4] NON DÉTECTÉE : x  (test_carte_7b.cpp)"
    yield "défaut de la carte 7B", juger({1: SAIN + defaut + "\n" + CARTE.replace("0 prob", "1 prob")}) == (False, [f"tranche 1 : `{defaut}`"])

    vert, points = juger({1: "BASE NON SAINE : test_a.cpp ne compile pas sans mutation\n"})
    yield "base cassée", not vert and points[0] == "tranche 1 : `BASE NON SAINE : test_a.cpp ne compile pas sans mutation`"

    vert, points = juger({1: "2 mutations, 1 problème(s)\n" + CARTE})
    yield "défaut illisible", not vert and points == ["tranche 1 : 1 problème(s) annoncé(s), 0 lu(s) dans le journal"]

    yield "travail du noyau en échec", juger({1: SAIN + CARTE}, noyau="failure") == (False, ["travail mutations-noyau : failure"])
    yield "horloge coupée", juger({1: SAIN + CARTE}, horloge="cancelled") == (False, ["travail mutations-horloge : cancelled"])

    texte = texte_du_bilan(False, [f"point {i}" for i in range(LIGNES_MAX + 3)], 2, "https://exemple/runs/1", "abc1234")
    yield "détail borné", "et 3 autres" in texte and f"point {LIGNES_MAX}\n" not in texte and "https://exemple/runs/1" in texte

    robot = "github-actions[bot]"
    autres = [{"number": 3, "title": "autre chose", "auteur": robot}, {"number": 4, "title": TITRE, "auteur": "quelqu-un"}]
    la_notre = {"number": 9, "title": TITRE, "auteur": robot}
    gh = FauxGh(*autres)
    yield "premier échec", "ouverte" in publier(False, "texte", gh) and gh.verbes() == ["list", "create"] and TITRE in gh.appels[1]
    gh = FauxGh(*autres, la_notre)
    yield "échec suivant", "complétée" in publier(False, "texte", gh) and gh.appels[1][1:3] == ("comment", "9")
    gh = FauxGh(*autres, la_notre)
    yield "retour au vert", "fermée" in publier(True, "texte", gh) and gh.appels[1][1:3] == ("close", "9")
    gh = FauxGh(*autres)
    yield "vert sans issue", "aucune" in publier(True, "texte", gh) and gh.verbes() == ["list"]


def main():
    resultats = list(essais())
    for nom, bon in resultats:
        if not bon:
            print(f"ECHEC   {nom}")
    echecs = sum(not bon for _, bon in resultats)
    print(f"{len(resultats)} essai(s) du bilan des mutations, {echecs} échec(s)")
    return 1 if echecs else 0


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
