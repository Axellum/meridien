"""La position qui quitte l'écran (ADR-0047), refaite en Python pour les scripts de capture.

Mêmes constantes que le firmware, LUES dans components/core/include/ecran/position_envoyee.hpp (jamais recopiées ici), même arrondi :
au multiple le plus proche, la moitié loin de zéro. Vers Vigie, le nœud de 0,05 ° (`noeud_vigie`) ; vers les tiers, deux décimales
(`centiemes`). Les deux s'écrivent avec deux décimales, sans « -0.00 ».
"""
import re
from pathlib import Path

HPP = Path(__file__).resolve().parents[2] / "components/core/include/ecran/position_envoyee.hpp"


def _source() -> str:
    return HPP.read_text(encoding="utf-8")


def _entier(nom: str) -> int:
    m = re.search(r"std::int32_t\s+" + nom + r"\s*=\s*(\d+)\s*;", _source())
    if not m:
        raise SystemExit(f"{nom} introuvable dans {HPP}")
    return int(m.group(1))


def cellule_vigie() -> str:
    """La valeur de `cell` envoyée à `/v1/point` (« 0.05 »)."""
    m = re.search(r"std::string_view\s+CELLULE_VIGIE\s*=\s*\"([^\"]*)\"\s*;", _source())
    if not m:
        raise SystemExit(f"CELLULE_VIGIE introuvable dans {HPP}")
    return m.group(1)


def arrondir_e5(v: int, pas: int) -> int:
    r = (abs(v) + pas // 2) // pas * pas
    return -r if v < 0 else r


def centiemes(v_e5: int) -> str:
    """e5 -> « 45.75 » : arrondi au centième de degré, la moitié loin de zéro, jamais « -0.00 »."""
    pas = _entier("PAS_TIERS_E5")
    c = arrondir_e5(v_e5, pas) // pas
    signe = "-" if c < 0 else ""
    c = abs(c)
    return f"{signe}{c // 100}.{c % 100:02d}"


def noeud_vigie(v_e5: int) -> str:
    """e5 -> la coordonnée du nœud de Vigie le plus proche, écrite comme le firmware (« 45.90 »)."""
    return centiemes(arrondir_e5(v_e5, _entier("NOEUD_VIGIE_E5")))
