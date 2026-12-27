"""Contrôle croisé : les couleurs des températures sont celles de la gamme commune, lancé par lancer.py (rien à compiler).

La gamme d'Axel (27/12/2026) est tenue en un seul endroit, docs/temperature-scale.json de vigie-api ; la carte Vigie de Home
Assistant, le site et l'appli ont chacun leur test. Ici, test/host/donnees/temperature-scale.json en est la copie, et les trois tables
de ecran/visuel_echelles.hpp doivent en sortir :
  - RAMPE_SOMBRE : chaque degré est le mélange des deux repères qui l'entourent, tel quel ;
  - RAMPE_CIEL et RAMPE_CLAIR : le même mélange, éclairci vers le blanc ou foncé vers le noir par pas de 5 % pour rester lisible.

Code de sortie non nul = une table s'écarte. Utilisable seul : python test/host/controle_temperature.py
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parents[2]
REFERENCE = RACINE / "test/host/donnees/temperature-scale.json"
ECHELLES = RACINE / "components/core/include/ecran/visuel_echelles.hpp"
DEGRES = 35
PAS = 0.05  # l'éclaircissement ou l'assombrissement, par pas
ARRONDI = 2  # écart admis par canal : l'arrondi du mélange, puis celui du pas

Couleur = tuple[int, ...]


def couleur(texte: str) -> Couleur:
    return tuple(int(texte[-6:][i : i + 2], 16) for i in (0, 2, 4))


def melange(reperes: list[list], degre: int) -> Couleur:
    """La couleur du degré entre les deux repères qui l'entourent."""
    for (d0, c0), (d1, c1) in zip(reperes, reperes[1:], strict=False):
        if d0 <= degre <= d1:
            part = (degre - d0) / (d1 - d0)
            return tuple(round(a + (b - a) * part) for a, b in zip(couleur(c0), couleur(c1), strict=True))
    raise ValueError(f"aucun repère autour de {degre} °C")


def proche(a: Couleur, b: Couleur) -> bool:
    return all(abs(x - y) <= ARRONDI for x, y in zip(a, b, strict=True))


def derive_de(vue: Couleur, base: Couleur, vers: int | None) -> bool:
    """`vue` est-elle `base`, ou `base` rapprochée de `vers` (255 blanc, 0 noir) d'un nombre entier de pas ?"""
    if vers is None:
        return proche(vue, base)
    pas = range(round(1 / PAS) + 1)
    return any(proche(vue, tuple(round(c + (vers - c) * PAS * k) for c in base)) for k in pas)


def table(source: str, nom: str) -> list[Couleur]:
    m = re.search(rf"inline constexpr Rampe {nom} = \{{\s*\{{([^}}]*)\}}", source)
    return [couleur(x) for x in re.findall(r"0x[0-9A-Fa-f]{6}", m.group(1))] if m else []


def controle_temperature() -> int:
    reference = json.loads(REFERENCE.read_text(encoding="utf-8"))
    source = ECHELLES.read_text(encoding="utf-8")
    echecs = 0
    for nom, theme, vers in (
        ("RAMPE_SOMBRE", "dark", None),
        ("RAMPE_CIEL", "dark", 255),
        ("RAMPE_CLAIR", "light", 0),
    ):
        teintes = table(source, nom)
        if len(teintes) != DEGRES:
            print(f"ECHEC températures : {nom} a {len(teintes)} teintes, pas {DEGRES}")
            echecs += 1
            continue
        for degre, vue in enumerate(teintes, 1):
            base = melange(reference[theme]["above"], degre)
            if not derive_de(vue, base, vers):
                print(f"ECHEC températures : {nom}, {degre} °C : {vue} ne vient pas de {base}")
                echecs += 1
    if echecs == 0:
        print("OK    températures : les trois tables viennent de la gamme commune")
    return echecs


if __name__ == "__main__":
    sys.exit(1 if controle_temperature() else 0)
