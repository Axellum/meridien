#!/usr/bin/env python3
"""Essais de tools/bilan_mutations.py : faux journaux, fausse commande gh. Ni réseau, ni compilateur."""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bilan_mutations import LIGNES_MAX, TITRE, bilan, publier, texte_du_bilan  # noqa: E402

SAIN = "--tranche 1/2 : 1 fichier(s)\n[ 1] détectée par un_test : la fonction n'existe pas\n\n2 mutations, 0 problème(s)\n"
CARTE_SAINE = SAIN + "\n33 mutations de la couche carte 7B, 0 problème(s)\n"


class FauxGh:
    """Se souvient des commandes reçues ; répond à « issue list » par les issues données."""

    def __init__(self, *issues):
        self.issues, self.appels = list(issues), []

    def __call__(self, *arguments):
        self.appels.append(arguments)
        return json.dumps(self.issues) if arguments[1] == "list" else "https://exemple/issues/7\n"

    def verbes(self):
        return [a[1] for a in self.appels]


def essais():
    yield "tout vert", bilan({1: SAIN, 2: CARTE_SAINE}, 2, "success", 4) == (True, [])

    vert, points = bilan({1: SAIN}, 2, "success", 4)
    yield "journal perdu", not vert and points == ["tranche 2 : aucun journal", "2 mutations essayées sur 4"]

    vert, points = bilan({1: SAIN, 2: "[ 1] détectée par un_test : x\n"}, 2, "success", 4)
    yield "tranche coupée", not vert and "tranche 2 : pas finie (arrêtée avant sa ligne finale)" in points

    vert, points = bilan({1: SAIN, 2: SAIN}, 2, "success", 5)
    yield "mutation oubliée par le découpage", not vert and points == ["4 mutations essayées sur 5"]

    for defaut in ("[12] NON DÉTECTÉE : le `gel` est perdu  (test_a.cpp)", "[ 3] MUTATION INAPPLICABLE (0 occurrence(s) de son texte) : x",
                   "[ 3] DÉTECTÉE PAR AUTRE CHOSE (le test t n'est pas en cause) : x", "[ 3] NON ÉVALUABLE en mode « syntaxe » : x",
                   "[ 3] COMPILATEUR EN ÉCHEC (code 254, aucune erreur dans le code) : x"):
        vert, points = bilan({1: f"{defaut}\n\n2 mutations, 1 problème(s)\n"}, 1, "success", 2)
        yield defaut[:24], not vert and points == [f"tranche 1 : `{defaut.replace('`', ' ')}`"]

    vert, points = bilan({1: SAIN + "[7B  4] NON DÉTECTÉE : x  (test_carte_7b.cpp)\n\n33 mutations de la couche carte 7B, 1 problème(s)\n"},
                         1, "success", 2)
    yield "défaut de la carte 7B", not vert and points == ["tranche 1 : `[7B  4] NON DÉTECTÉE : x  (test_carte_7b.cpp)`"]

    vert, points = bilan({1: "BASE NON SAINE : test_a.cpp ne compile pas sans mutation\n"}, 1, "success", 2)
    yield "base cassée", not vert and points[0] == "tranche 1 : `BASE NON SAINE : test_a.cpp ne compile pas sans mutation`"

    vert, points = bilan({1: "2 mutations, 1 problème(s)\n"}, 1, "success", 2)
    yield "défaut illisible", not vert and points == ["tranche 1 : 1 problème(s) annoncé(s), 0 lu(s) dans le journal"]

    vert, points = bilan({1: SAIN}, 1, "cancelled", 2)
    yield "horloge", not vert and points == ["mutations de main/horloge.cpp : cancelled"]

    texte = texte_du_bilan(False, [f"point {i}" for i in range(LIGNES_MAX + 3)], 2, "https://exemple/runs/1", "abc1234")
    yield "détail borné", "et 3 autres" in texte and f"point {LIGNES_MAX}\n" not in texte and "https://exemple/runs/1" in texte

    autre, la_notre = {"number": 3, "title": "autre chose"}, {"number": 9, "title": TITRE}
    gh = FauxGh(autre)
    yield "premier échec", "ouverte" in publier(False, "texte", gh) and gh.verbes() == ["list", "create"] and TITRE in gh.appels[1]
    gh = FauxGh(autre, la_notre)
    yield "échec suivant", "complétée" in publier(False, "texte", gh) and gh.appels[1][1:3] == ("comment", "9")
    gh = FauxGh(autre, la_notre)
    yield "retour au vert", "fermée" in publier(True, "texte", gh) and gh.appels[1][1:3] == ("close", "9")
    gh = FauxGh(autre)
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
