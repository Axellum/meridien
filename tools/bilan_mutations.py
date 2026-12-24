#!/usr/bin/env python3
"""Bilan du passage hebdomadaire des mutations (.github/workflows/mutations.yml) : lit le journal de chaque tranche, dit si TOUT est
passé, et rend l'échec visible par une issue.

    python tools/bilan_mutations.py --journaux DOSSIER --tranches 8 --noyau success --horloge success   # le bilan seul
    ... --publier                                                                                       # et l'issue (demande `gh`)

« Tout est passé » se prouve par le compte : chaque tranche a écrit sa ligne finale « N mutations, 0 problème(s) » et la somme des N
est le nombre de mutations du dépôt ; les mutations de la carte 7B, lancées après les autres dans une seule tranche, ont leur propre
ligne finale ; et GitHub dit les deux travaux réussis. Une tranche coupée par la limite de temps, un journal perdu ou une mutation
oubliée par le découpage donnent donc un échec, même si aucun test ne s'est plaint.

Une seule issue, retrouvée par son titre : ouverte au premier échec, complétée par un commentaire à chaque nouvel échec, fermée au
premier passage vert. Essais : tools/test_bilan_mutations.py (aucun réseau).
"""
import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parents[1]
TITRE = "Mutations du noyau : le passage de la semaine a échoué"
AUTEUR = "github-actions[bot]"  # celui des issues ouvertes avec le jeton du passage
LIGNES_MAX = 40  # une base cassée ferait échouer des centaines de mutations : le détail reste dans le passage

FINALE = re.compile(r"^(\d+) mutations, (\d+) problème\(s\)$", re.MULTILINE)
CARTE = re.compile(r"^(\d+) mutations de la couche carte 7B, (\d+) problème\(s\)$", re.MULTILINE)
DEFAUT = re.compile(r"^(?:\[[^\]]+\] (?:MUTATION INAPPLICABLE|NON DÉTECTÉE|DÉTECTÉE PAR AUTRE CHOSE|NON ÉVALUABLE|COMPILATEUR EN ÉCHEC)"
                    r"|BASE NON SAINE).*$", re.MULTILINE)


def bilan(journaux, tranches, noyau, horloge, attendues, attendues_7b):
    """`journaux` : {numéro de tranche: texte} ; `noyau` et `horloge` : résultats des travaux selon GitHub. Retourne (vert, liste des
    points à signaler)."""
    points, vues, vues_7b = [], 0, []
    for n in range(1, tranches + 1):
        texte = journaux.get(n)
        if texte is None:
            points.append(f"tranche {n} : aucun journal")
            continue
        defauts = DEFAUT.findall(texte)
        points += [f"tranche {n} : `{d.replace('`', ' ')}`" for d in defauts]
        finale = FINALE.search(texte)
        if finale is None:
            points.append(f"tranche {n} : pas finie (arrêtée avant sa ligne finale)")
            continue
        vues += int(finale[1])
        carte = CARTE.findall(texte)
        vues_7b += [int(n_7b) for n_7b, _ in carte]
        problemes = int(finale[2]) + sum(int(p) for _, p in carte)
        if problemes != len(defauts):
            points.append(f"tranche {n} : {problemes} problème(s) annoncé(s), {len(defauts)} lu(s) dans le journal")
    if vues != attendues:
        points.append(f"{vues} mutations essayées sur {attendues}")
    if vues_7b != [attendues_7b]:
        points.append(f"carte 7B : {sum(vues_7b)} mutations essayées sur {attendues_7b}, dans {len(vues_7b)} tranche(s) au lieu d'une")
    if noyau != "success":
        points.append(f"travail mutations-noyau : {noyau}")
    if horloge != "success":
        points.append(f"travail mutations-horloge : {horloge}")
    return not points, points


def texte_du_bilan(vert, points, attendues, url, commit):
    if vert:
        return f"Les {attendues} mutations du noyau, celles de la carte 7B et de l'horloge sont détectées (commit {commit}).\n\nPassage : {url}\n"
    lignes = [f"- {p}" for p in points[:LIGNES_MAX]]
    if len(points) > LIGNES_MAX:
        lignes.append(f"- … et {len(points) - LIGNES_MAX} autres, dans le passage")
    return (f"Le passage complet des mutations n'est pas vert (commit {commit}).\n\n" + "\n".join(lignes) + f"\n\nPassage : {url}\n\n"
            "Une mutation est une erreur mise exprès dans le code ; « non détectée » veut dire qu'aucun test ne la voit. Que faire : "
            "`docs/outils.md`, « Mutations ». Message automatique ; l'issue se ferme seule au prochain passage vert.\n")


def publier(vert, texte, gh):
    """`gh` : fonction qui lance la commande gh et rend sa sortie. Retourne ce qui a été fait, en clair."""
    # `--app github-actions` ne rend rien sans `--search` (essayé le 24/12/2026) : c'est l'auteur qu'il faut donner. Le filtre écarte
    # l'issue du même titre qu'ouvrirait quelqu'un d'autre.
    ouvertes = json.loads(gh("issue", "list", "--state", "open", "--author", AUTEUR, "--limit", "100", "--json", "number,title"))
    numero = next((str(i["number"]) for i in ouvertes if i["title"] == TITRE), None)
    if vert:
        if numero is None:
            return "passage vert, aucune issue à fermer"
        gh("issue", "close", numero, "--comment", texte)
        return f"passage vert, issue {numero} fermée"
    if numero is None:
        return "issue ouverte : " + gh("issue", "create", "--title", TITRE, "--body", texte).strip()
    gh("issue", "comment", numero, "--body", texte)
    return f"issue {numero} complétée"


def commande_gh(*arguments):
    return subprocess.run(["gh", *arguments], check=True, stdout=subprocess.PIPE, text=True, encoding="utf-8").stdout


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--journaux", type=Path, required=True, help="dossier des fichiers mutations-<tranche>.log")
    ap.add_argument("--tranches", type=int, required=True, help="nombre de tranches attendues")
    ap.add_argument("--noyau", required=True, help="résultat du job mutations-noyau (success, failure, cancelled…)")
    ap.add_argument("--horloge", required=True, help="résultat du job mutations-horloge")
    ap.add_argument("--publier", action="store_true", help="ouvre, complète ou ferme l'issue")
    a = ap.parse_args()

    sys.path.insert(0, str(RACINE / "test" / "host"))
    import lancer  # noqa: PLC0415  (la liste des mutations du dépôt, rien n'est compilé)
    from mutations_carte_7b import MUTATIONS_CARTE_7B  # noqa: PLC0415

    attendues = len(lancer.MUTATIONS)
    journaux = {}
    for f in a.journaux.rglob("mutations-*.log"):
        journaux[int(f.stem.rsplit("-", 1)[1])] = f.read_text(encoding="utf-8", errors="replace")
    vert, points = bilan(journaux, a.tranches, a.noyau, a.horloge, attendues, len(MUTATIONS_CARTE_7B))
    e = os.environ
    url = f"{e.get('GITHUB_SERVER_URL', '')}/{e.get('GITHUB_REPOSITORY', '')}/actions/runs/{e.get('GITHUB_RUN_ID', '')}"
    texte = texte_du_bilan(vert, points, attendues, url, e.get("GITHUB_SHA", "inconnu")[:7])
    print(texte)
    if e.get("GITHUB_STEP_SUMMARY"):
        with open(e["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as resume:
            resume.write(texte)
    if a.publier:
        print(publier(vert, texte, commande_gh))
    return 0 if vert else 1


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
