#!/usr/bin/env python3
"""Capture des VRAIES réponses de la météo de Vigie (`GET /v1/point`) pour les tests du lecteur (vigie_point.hpp).

    python test/host/capturer_vigie_point.py                          # capture tous les lieux de LIEUX dans donnees/
    python test/host/capturer_vigie_point.py --seulement lorient,oslo
    python test/host/capturer_vigie_point.py --a-cote CHEMIN          # écrit ailleurs (pour comparer sans toucher aux fixtures)

L'adresse est celle de l'appareil : l'adresse publique est LUE dans components/core/include/ecran/vigie_requete.hpp
(ADRESSE_PUBLIQUE) et les morceaux du chemin dans vigie_point_requete.hpp (REQUETE_DEBUT, REQUETE_MILIEU, REQUETE_CELLULE,
REQUETE_FIN), jamais recopiés ici. Les coordonnées partent au nœud de 0,05 ° le plus proche avec `cell=0.05`, comme le fait le
firmware (position_envoyee.py, ADR-0047) ; les captures de LISEZMOI_vigie_point.md ont été faites avant, à trois décimales. Comme le firmware,
le script demande « Accept-Encoding: gzip ».

Pour chaque lieu : `vigie_point_<nom>.json` = le corps tel que l'API l'a rendu (décompressé, octet pour octet) et une ligne dans
`vigie_point_captures.json` : adresse, instant du serveur, fuseau IANA du lieu (celui que l'appareil connaît par la ville choisie et
passe au lecteur), tailles sur le fil (gzip) et décompressée, durée, en-têtes utiles. Ce script appelle le réseau : à lancer à la
main, pas dans le contrôle. La météo change d'une heure à l'autre : une capture n'est valable qu'à son instant (`server_utc`), que
les tests prennent pour « maintenant ». La route `/v1/point` de l'instance publique est limitée à 10 requêtes par minute et par
adresse : le script attend 8 secondes entre deux lieux.
"""
import argparse
import gzip
import json
import re
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

from position_envoyee import cellule_vigie, noeud_vigie

ICI = Path(__file__).resolve().parent
RACINE = ICI.parents[1]
DONNEES = ICI / "donnees"
VIGIE_HPP = RACINE / "components/core/include/ecran/vigie_requete.hpp"
POINT_HPP = RACINE / "components/core/include/ecran/vigie_point_requete.hpp"

# nom du fichier, latitude e5, longitude e5, fuseau IANA du lieu, ce que ce lieu apporte aux tests
LIEUX = [
    ("lorient", 4774800, -337000, "Europe/Paris",
     "France (Météo-France AROME et ARPEGE par la passerelle de Vigie) : pluie proche du radar PIAF, douze pas de 5 min"),
    ("strasbourg", 4858000, 775000, "Europe/Paris",
     "France, il pleut au radar à la capture : intensités PIAF non nulles"),
    ("oslo", 5991390, 1075220, "Europe/Oslo",
     "hors de France : pluie proche d'Open-Meteo (quatre quarts d'heure, le premier déjà écoulé), jour court de décembre"),
    ("adelaide", -3492850, 13860070, "Australia/Adelaide",
     "fuseau à la demi-heure (UTC+10:30 en décembre) : heures de la source à la demi-heure UTC ; été austral"),
    ("fort_de_france", 1461610, -6105880, "America/Martinique",
     "Antilles : radar de Météo-France prolongé par Vigie (demi-heure, six pas de 5 min) si l'instance a sa passerelle"),
    ("biarritz", 4348320, -155860, "Europe/Paris",
     "France, 13/12/2026 : `moon.passes` (le trajet de la lune) et le vent de chaque jour (`daily[].wind_deg`, `gust_max`)"),
]


def morceaux(source: str, nom: str, fichier: Path) -> str:
    """Valeur d'une constante `std::string_view NOM = "…";` : les littéraux voisins sont recollés."""
    m = re.search(r"std::string_view\s+" + nom + r"\s*=\s*((?:\s*\"(?:[^\"\\]|\\.)*\")+)\s*;", source)
    if not m:
        raise SystemExit(f"{nom} introuvable dans {fichier}")
    return "".join(re.findall(r"\"((?:[^\"\\]|\\.)*)\"", m.group(1)))


def adresse(lat_e5: int, lon_e5: int) -> str:
    vigie = VIGIE_HPP.read_text(encoding="utf-8")
    point = POINT_HPP.read_text(encoding="utf-8")
    return (morceaux(vigie, "ADRESSE_PUBLIQUE", VIGIE_HPP) + morceaux(point, "REQUETE_DEBUT", POINT_HPP)
            + noeud_vigie(lat_e5) + morceaux(point, "REQUETE_MILIEU", POINT_HPP) + noeud_vigie(lon_e5)
            + morceaux(point, "REQUETE_CELLULE", POINT_HPP) + cellule_vigie() + morceaux(point, "REQUETE_FIN", POINT_HPP))


def resume(donnees: dict) -> dict:
    """Ce que la capture contient pour le lecteur : de quoi choisir les lieux sans rouvrir le fichier."""
    nc = donnees.get("rain_nowcast") or {}
    rh = donnees.get("rain_hourly") or {}
    sh = donnees.get("sky_hourly") or {}
    return {
        "fournisseur": donnees.get("weather_provider"),
        "repli": donnees.get("fallback_used"),
        "heures": len(donnees.get("hourly") or []),
        "jours": len(donnees.get("daily") or []),
        "pluie_14j": len(rh.get("mm_per_step") or []),
        "ciel_14j": len(sh.get("shortwave_wm2") or []),
        "proche_pas_min": nc.get("interval_minutes"),
        "proche_horizon_min": nc.get("horizon_minutes"),
        "proche_5min": len(nc.get("rate_5m_mm_h") or []),
        "proche_max_mm_h": nc.get("max_mm_h"),
    }


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seulement", help="noms de lieux séparés par des virgules")
    ap.add_argument("--a-cote", help="dossier de sortie (par défaut test/host/donnees)")
    a = ap.parse_args()
    sortie = Path(a.a_cote) if a.a_cote else DONNEES
    sortie.mkdir(parents=True, exist_ok=True)
    voulus = {m.strip() for m in a.seulement.split(",")} if a.seulement else None
    index = {}
    index_fichier = sortie / "vigie_point_captures.json"
    if index_fichier.exists():
        index = json.loads(index_fichier.read_text(encoding="utf-8"))
    echecs = 0
    premier = True
    for nom, lat, lon, iana, _ in LIEUX:
        if voulus is not None and nom not in voulus:
            continue
        if not premier:
            time.sleep(8)  # 10 requêtes par minute et par adresse au plus sur cette route
        premier = False
        url = adresse(lat, lon)
        requete = urllib.request.Request(url, headers={"Accept-Encoding": "gzip", "User-Agent": "meridien-tests/1"})
        debut = time.perf_counter()
        try:
            with urllib.request.urlopen(requete, timeout=60) as r:
                fil, code, entetes = r.read(), r.status, r.headers
        except urllib.error.HTTPError as erreur:
            fil, code, entetes = erreur.read(), erreur.code, erreur.headers
        except OSError as erreur:
            print(f"  ECHEC   {nom}: {erreur}")
            echecs += 1
            continue
        duree_ms = int((time.perf_counter() - debut) * 1000)
        compresse = fil[:2] == b"\x1f\x8b"
        corps = gzip.decompress(fil) if compresse else fil
        if code != 200:
            print(f"  ECHEC   {nom}: HTTP {code} {corps[:200]!r}")
            echecs += 1
            continue
        donnees = json.loads(corps)
        (sortie / f"vigie_point_{nom}.json").write_bytes(corps)
        index[nom] = {
            "url": url,
            "http": code,
            "serveur_utc": donnees["server_utc"],
            "fuseau": iana,
            "latitude_e5": lat,
            "longitude_e5": lon,
            "octets_sur_le_fil": len(fil),
            "octets_decompresses": len(corps),
            "octets_gzip_niveau_9": len(gzip.compress(corps, 9)),
            "duree_ms": duree_ms,
            "content_encoding": entetes.get("Content-Encoding"),
            "cache_control": entetes.get("Cache-Control"),
            "contenu": resume(donnees),
        }
        print(f"  ok      {nom}: {len(fil)} octets sur le fil, {len(corps)} décompressés, {duree_ms} ms ; {index[nom]['contenu']}")
    index_fichier.write_text(json.dumps(index, ensure_ascii=False, indent=1, sort_keys=True) + "\n", encoding="utf-8")
    return 1 if echecs else 0


if __name__ == "__main__":
    sys.exit(main())
