#!/usr/bin/env python3
"""Contrôle INDÉPENDANT du lecteur de la météo de Vigie (components/core/include/ecran/vigie_point.hpp, ADR-0031).

    python test/host/controle_python_vigie_point.py              # (ré)génère donnees/*vigie_point*.inc
    python test/host/controle_python_vigie_point.py --verifier   # ne modifie rien : échoue si un .inc n'est pas à jour

Entrées : les réponses RÉELLES de `GET /v1/point?…&compact=false` capturées par test/host/capturer_vigie_point.py
(donnees/vigie_point_<lieu>.json, index donnees/vigie_point_captures.json, voir donnees/LISEZMOI_vigie_point.md).
Sorties (générées, ne pas modifier à la main) :
  vigie_point_<lieu>.inc            la réponse en littéraux bruts C++ (morceaux recollés par joindre() du test)
  attendu_vigie_point_<lieu>.inc    ce que le lecteur doit produire (la météo de l'écran actuel puis les prévisions riches),
                                    une valeur par ligne {valeur, tolérance}, dans l'ordre de `aplatir_vigie()` du test
  lieux_vigie_point.inc             {nom, reçu à, latitude e5, longitude e5, fuseau, crédit attendu} de chaque capture

Aucune ligne de C++ n'est reprise : les réponses sont relues avec json.loads(parse_float=Decimal), les jours avec zoneinfo, le
soleil avec l'algorithme de l'US Naval Observatory (controle_python_fournisseurs.py ; le noyau emploie celui du NOAA), la
direction dominante d'un jour avec math.atan2 (le noyau cherche le degré au produit scalaire le plus grand dans une table
de sinus). Les règles (quel champ, ce qui reste inconnu) viennent de la documentation du schéma de vigie_api
(app/models/schemas.py : HourlyWeatherPoint, RainHourly, SkyHourly, RainNowcast ; ADR 0080 : chaque valeur d'une heure porte sur
l'heure qui commence à son `time_utc`, rien n'est recalé) et des captures, écrites ici dans un autre ordre. Tolérances : 0 partout, sauf ce qui dépend du soleil (lecture_fournisseurs.Soleil) et la direction dominante (1 degré).
"""
import argparse
import json
import re
import math
import sys
from datetime import datetime, timedelta
from decimal import ROUND_HALF_UP, Decimal
from pathlib import Path
from zoneinfo import ZoneInfo

ICI = Path(__file__).resolve().parent
DONNEES = ICI / "donnees"
sys.path.insert(0, str(ICI))
import controle_python_fournisseurs as cpf  # noqa: E402  (soleil indépendant, découpe en morceaux)
import lecture_fournisseurs as lf  # noqa: E402  (arrondi, décalage, soleil)

ENTETE = "// FICHIER GÉNÉRÉ par test/host/controle_python_vigie_point.py : ne pas modifier à la main.\n"
DIX = lf.DIX_INCONNU  # -32768
ENT = lf.ENT_INCONNU  # -1
PCT = 255
LIEUX = ["lorient", "strasbourg", "oslo", "adelaide", "fort_de_france", "biarritz"]
HEURES_ECRAN, JOURS_ECRAN, QUARTS_MAX = 24, 7, 9
HEURES_FRISE, JOURS_FRISE, SERIE_MAX, PROCHE_MAX = 72, 14, 336, 12
AROMEPI_MAX, CODE_INCONNU, GRAIN_1H_JUSQU_A_H = 24, 255, 72
LUNE_MAX = 18
# Genre de précipitation d'AROME-PI -> numéro de visuel::GenreAromePi (vigie_api, app/models/shortterm.py : PrecipitationKind ; 0 = inconnu)
GENRES_AROMEPI = {"none": 1, "rain": 2, "drizzle": 3, "freezing": 4, "snow": 5, "wet_snow": 6, "rain_snow": 7,
                  "ice_pellets": 8, "snow_pellets": 9, "hail": 10}
DIRECTION_HEURES_MIN = 12


def fixe(d, decimales):
    return lf.fixe(d, decimales)


def ou(d, decimales, inconnu=DIX):
    return inconnu if d is None else fixe(d, decimales)


def ent(d):
    return ENT if d is None else fixe(d, 0)


def demi_haut(d):
    return int(Decimal(d).quantize(Decimal(1), rounding=ROUND_HALF_UP))


def quatre_decimales(d):
    return Decimal(d).quantize(Decimal("0.0001"), rounding=ROUND_HALF_UP)


def minuit(jour, zone):
    return int(datetime(jour.year, jour.month, jour.day, tzinfo=zone).timestamp())


def dominante(heures, debut, fin):
    """Direction (degrés entiers) de la somme des vecteurs vent des heures [debut, fin), ou -1."""
    x = y = 0.0
    n = 0
    for h in heures:
        if not debut <= h["time_utc"] < fin or h.get("wind_deg") is None or h.get("wind_kmh") is None:
            continue
        v = fixe(h["wind_kmh"], 1)
        a = math.radians(int(h["wind_deg"]))
        x += v * math.sin(a)
        y += v * math.cos(a)
        n += 1
    if n < DIRECTION_HEURES_MIN or (abs(x) < 1e-9 and abs(y) < 1e-9):
        return ENT
    d = round(math.degrees(math.atan2(x, y))) % 360
    return d


class Plat(lf.Plat):
    pass


def lire(doc, recu, lat_e5, lon_e5, iana):
    zone = ZoneInfo(iana)
    sol = lf.Soleil(cpf.soleil, lat_e5, lon_e5, iana)
    p = Plat()
    cur = doc["current"]
    heures = doc["hourly"]
    n = len(heures)
    i0 = next((i for i, h in enumerate(heures) if h["time_utc"] + 3600 > recu), n)
    en_cours = i0 < n and heures[i0]["time_utc"] <= recu
    # Chaque heure est lue à sa propre étiquette, quel que soit le service relayé (ADR 0080 de vigie_api) : les valeurs instantanées
    # sont celles de `time_utc`, celles de l'heure (pluie, probabilité, rafale, UV, lumière, code) portent sur [t, t + 1 h).

    def jour_de(h):
        if h.get("is_day") is not None:
            return (bool(h["is_day"]), 0)
        return sol.est_jour(h["time_utc"])

    # ---------------- météo de l'écran actuel ----------------
    p.ajouter("instant_s", doc["server_utc"])
    p.ajouter("decalage_utc_s", lf.decalage_s(recu, zone))
    p.ajouter("temperature", fixe(cur["temp_c"], 1))
    p.ajouter("ressentie", ou(cur.get("feels_like_c"), 1))
    p.ajouter("code", cur["weather_code"])
    est, tol = sol.est_jour(doc["server_utc"])
    p.ajouter("jour", int(est), tol)
    p.ajouter("vent", ou(cur.get("wind_kmh"), 1))
    p.ajouter("rafales", ou(cur.get("gust_kmh"), 1))
    p.ajouter("direction", ent(cur.get("wind_deg")))
    p.ajouter("pression", ou(cur.get("pressure_hpa"), 1))
    p.ajouter("humidite", ent(cur.get("humidity_pct")))
    p.ajouter("proba", ent(heures[i0].get("precipitation_probability_pct")) if en_cours else ENT)

    aujourd_hui = datetime.fromtimestamp(recu, zone).date()
    jours = [j for j in doc["daily"] if datetime.fromisoformat(j["date"]).date() >= aujourd_hui]
    assert jours and datetime.fromisoformat(jours[0]["date"]).date() == aujourd_hui, "daily[0] doit être aujourd'hui"
    complets = []
    for j in jours[:JOURS_ECRAN]:
        if j.get("code") is None or j.get("tmin") is None or j.get("tmax") is None:
            break
        complets.append(j)

    def bornes(j):
        d = datetime.fromisoformat(j["date"]).date()
        return minuit(d, zone), minuit(d + timedelta(days=1), zone)

    def soleil_min(j):
        if j.get("sunshine_h") is None:
            return ENT
        return demi_haut(quatre_decimales(j["sunshine_h"]) * 60)

    p.ajouter("nb_jours", len(complets))
    for k, j in enumerate(complets):
        d0, d1 = bornes(j)
        lever, coucher, t = sol.lever_coucher(d0, d1)
        p.ajouter(f"jours[{k}].date_s", d0)
        p.ajouter(f"jours[{k}].code", j["code"])
        p.ajouter(f"jours[{k}].min", fixe(j["tmin"], 1))
        p.ajouter(f"jours[{k}].max", fixe(j["tmax"], 1))
        p.ajouter(f"jours[{k}].lever", lever, t)
        p.ajouter(f"jours[{k}].coucher", coucher, t)
        p.ajouter(f"jours[{k}].uv_max", ou(j.get("uv_max"), 1))
        p.ajouter(f"jours[{k}].proba_max", ent(j.get("rain_probability_pct")))

    p.ajouter("precip_courante", ou(cur.get("rain_1h_mm"), 1))
    p.ajouter("nuages", ent(heures[i0].get("cloud_cover_pct")) if en_cours else ENT)
    ecran = []
    for i in range(i0, min(n, i0 + HEURES_ECRAN)):
        if heures[i].get("temp_c") is None or heures[i].get("weather_code") is None:
            break
        ecran.append(i)
    p.ajouter("nb_heures", len(ecran))
    for k, i in enumerate(ecran):
        h = heures[i]
        nom = f"heures[{k}]"
        p.ajouter(f"{nom}.debut_s", h["time_utc"])
        p.ajouter(f"{nom}.temperature", fixe(h["temp_c"], 1))
        p.ajouter(f"{nom}.ressentie", ou(h.get("feels_like_c"), 1))
        p.ajouter(f"{nom}.humidite", ENT)  # Vigie ne la donne pas par heure
        p.ajouter(f"{nom}.proba", ent(h.get("precipitation_probability_pct")))
        p.ajouter(f"{nom}.precip", ou(h.get("precipitation_mm"), 1))
        p.ajouter(f"{nom}.code", h["weather_code"])
        p.ajouter(f"{nom}.nuages", ent(h.get("cloud_cover_pct")))
        p.ajouter(f"{nom}.vent", ou(h.get("wind_kmh"), 1))
        p.ajouter(f"{nom}.rafales", ou(h.get("wind_gust_kmh"), 1))
        p.ajouter(f"{nom}.direction", ent(h.get("wind_deg")))
        p.ajouter(f"{nom}.uv", ou(h.get("uv_index"), 1))
        est, tol = jour_de(h)
        p.ajouter(f"{nom}.jour", int(est), tol)
    p.ajouter("riche.nb_jours", len(complets))
    for k, j in enumerate(complets):
        d0, d1 = bornes(j)
        nom = f"riche.jours[{k}]"
        p.ajouter(f"{nom}.ressentie_min", DIX)
        p.ajouter(f"{nom}.ressentie_max", DIX)
        p.ajouter(f"{nom}.ensoleillement_min", soleil_min(j))
        p.ajouter(f"{nom}.precip", ou(j.get("rain_mm"), 1))
        p.ajouter(f"{nom}.neige", ou(j.get("snowfall_cm"), 1))
        p.ajouter(f"{nom}.heures_precip", ENT)
        p.ajouter(f"{nom}.vent_max", ou(j.get("wind_max"), 1))
        p.ajouter(f"{nom}.rafales_max", DIX)
        p.ajouter(f"{nom}.direction", dominante(heures, d0, d1), 1)

    nc = doc["rain_nowcast"]
    quarts = nc["mm_per_step"][:QUARTS_MAX]
    assert nc["interval_minutes"] == 15 and all(v is not None for v in quarts)
    p.ajouter("nb_quarts", len(quarts))
    p.ajouter("quarts_debut_s", nc["start_utc"])
    for k, v in enumerate(quarts):
        p.ajouter(f"quarts[{k}]", fixe(v, 1))

    # ---------------- prévisions riches ----------------
    p.ajouter("prev.source", 1)  # SourcePrevisions::Vigie
    p.ajouter("prev.recu_s", recu)
    for nom, cle in (("bas", "cloud_low_pct"), ("moyens", "cloud_mid_pct"), ("hauts", "cloud_high_pct"),
                     ("total", "cloud_cover_pct")):
        p.ajouter(f"prev.nuages_{nom}", ent(heures[i0].get(cle)) if en_cours else ENT)
    p.ajouter("prev.aqi_eu", ent(cur.get("aqi_eu")))

    rain = doc.get("rain_hourly")
    sky = doc.get("sky_hourly")
    temp = doc.get("temp_hourly")  # vigie-api du 10/12/2026 ; absente des captures plus anciennes
    debut_serie = rain["start_utc"] if rain else (sky["start_utc"] if sky else (temp["start_utc"] if temp else 0))
    pluie = [DIX] * SERIE_MAX
    nb_pluie = 0
    if rain:
        assert rain["interval_minutes"] == 60
        valeurs = rain["mm_per_step"]
        nb_pluie = min(len(valeurs), SERIE_MAX)  # autant d'heures que Vigie en donne (335 pour 14 jours d'Open-Meteo)
        for i in range(nb_pluie):
            pluie[i] = ou(valeurs[i], 2)
    ciel = {"bas": [PCT] * SERIE_MAX, "moyens": [PCT] * SERIE_MAX, "hauts": [PCT] * SERIE_MAX, "lumiere": [ENT] * SERIE_MAX}
    nb_ciel = 0
    if sky:
        assert sky["interval_minutes"] == 60 and (sky["start_utc"] - debut_serie) % 3600 == 0
        dec = (sky["start_utc"] - debut_serie) // 3600
        for k in range(len(sky["cloud_low_pct"])):
            i = dec + k
            if 0 <= i < SERIE_MAX:
                for nom, cle in (("bas", "cloud_low_pct"), ("moyens", "cloud_mid_pct"), ("hauts", "cloud_high_pct")):
                    v = sky[cle][k]
                    ciel[nom][i] = PCT if v is None else int(v)
                ciel["lumiere"][i] = ent(sky["shortwave_wm2"][k])
                nb_ciel = i + 1
    temperatures = [DIX] * SERIE_MAX
    nb_temp = 0
    if temp and any(v is not None for v in temp["temp_c"]):
        assert temp["interval_minutes"] == 60 and (temp["start_utc"] - debut_serie) % 3600 == 0
        dec = (temp["start_utc"] - debut_serie) // 3600
        for k, v in enumerate(temp["temp_c"]):
            i = dec + k
            if 0 <= i < SERIE_MAX:
                temperatures[i] = ou(v, 1)
                nb_temp = i + 1

    frise = list(range(i0, min(n, i0 + HEURES_FRISE)))
    p.ajouter("prev.nb_heures", len(frise))
    for k, i in enumerate(frise):
        h = heures[i]
        nom = f"prev.heures[{k}]"
        p.ajouter(f"{nom}.instant_s", h["time_utc"])
        p.ajouter(f"{nom}.temp", ou(h.get("temp_c"), 1))
        p.ajouter(f"{nom}.code", ent(h.get("weather_code")))
        est, tol = jour_de(h)
        p.ajouter(f"{nom}.jour", int(est), tol)
        p.ajouter(f"{nom}.pluie_cent", ou(h.get("precipitation_mm"), 2))
        p.ajouter(f"{nom}.proba", ent(h.get("precipitation_probability_pct")))
        p.ajouter(f"{nom}.vent", ou(h.get("wind_kmh"), 1))
        p.ajouter(f"{nom}.rafales", ou(h.get("wind_gust_kmh"), 1))
        p.ajouter(f"{nom}.direction", ent(h.get("wind_deg")))
        p.ajouter(f"{nom}.bas", ent(h.get("cloud_low_pct")))
        p.ajouter(f"{nom}.moyens", ent(h.get("cloud_mid_pct")))
        p.ajouter(f"{nom}.hauts", ent(h.get("cloud_high_pct")))
        p.ajouter(f"{nom}.total", ent(h.get("cloud_cover_pct")))  # la couverture TOTALE de l'heure (ADR-0033, point 12)
        lumiere = ent(h.get("shortwave_wm2"))
        rang = (h["time_utc"] - debut_serie) // 3600
        if nb_ciel and 0 <= rang < max(nb_pluie, nb_ciel) and ciel["lumiere"][rang] != ENT:
            lumiere = ciel["lumiere"][rang]  # sky_hourly : le rayonnement de l'heure qui commence, quand il le donne
        p.ajouter(f"{nom}.lumiere", lumiere)
        p.ajouter(f"{nom}.uv", ou(h.get("uv_index"), 1))

    p.ajouter("prev.nb_jours", min(len(jours), JOURS_FRISE))
    for k, j in enumerate(jours[:JOURS_FRISE]):
        d0, d1 = bornes(j)
        nom = f"prev.jours[{k}]"
        p.ajouter(f"{nom}.date_s", d0)
        p.ajouter(f"{nom}.code", ent(j.get("code")))
        p.ajouter(f"{nom}.min", ou(j.get("tmin"), 1))
        p.ajouter(f"{nom}.max", ou(j.get("tmax"), 1))
        p.ajouter(f"{nom}.pluie", ou(j.get("rain_mm"), 1))
        p.ajouter(f"{nom}.proba", ent(j.get("rain_probability_pct")))
        p.ajouter(f"{nom}.ensoleillement", soleil_min(j))
        p.ajouter(f"{nom}.vent_max", ou(j.get("wind_max"), 1))
        # la direction du jour que Vigie donne (vigie-api#277), sinon celle des heures connues du jour
        if j.get("wind_deg") is not None:
            p.ajouter(f"{nom}.direction", int(j["wind_deg"]) % 360)
        else:
            p.ajouter(f"{nom}.direction", dominante(heures, d0, d1), 1)
        p.ajouter(f"{nom}.uv", ou(j.get("uv_max"), 1))
        p.ajouter(f"{nom}.neige", ou(j.get("snowfall_cm"), 1))
        p.ajouter(f"{nom}.rafales_max", ou(j.get("gust_max"), 1))

    nb_serie = max(nb_pluie, nb_ciel, nb_temp)
    p.ajouter("prev.nb_serie", nb_serie)
    p.ajouter("prev.serie_debut_s", debut_serie if nb_serie else 0)
    for i in range(nb_serie):
        p.ajouter(f"prev.serie[{i}].pluie", pluie[i])
        p.ajouter(f"prev.serie[{i}].bas", ciel["bas"][i])
        p.ajouter(f"prev.serie[{i}].moyens", ciel["moyens"][i])
        p.ajouter(f"prev.serie[{i}].hauts", ciel["hauts"][i])
        p.ajouter(f"prev.serie[{i}].lumiere", ciel["lumiere"][i])
        p.ajouter(f"prev.serie[{i}].temp", temperatures[i])

    if nc.get("rate_5m_mm_h") is not None:  # radar : des intensités de 5 min
        valeurs, facteur, pas, source = nc["rate_5m_mm_h"], 1, 300, 1
    else:  # modèles : des cumuls, ramenés à l'heure
        valeurs, facteur, pas, source = nc["mm_per_step"], 60 // nc["interval_minutes"], nc["interval_minutes"] * 60, 2
    valeurs = valeurs[:PROCHE_MAX]
    p.ajouter("prev.nb_proche", len(valeurs))
    p.ajouter("prev.proche_debut_s", nc["start_utc"])
    p.ajouter("prev.proche_pas_s", pas)
    p.ajouter("prev.proche_source", source)
    for k, v in enumerate(valeurs):
        p.ajouter(f"prev.proche[{k}]", DIX if v is None else demi_haut(quatre_decimales(v) * facteur * 100))

    # ---------------- pas de 15 min d'AROME-PI (`short_term`, France seulement ; ADR-0037) ----------------
    court = doc.get("short_term")
    pas = []
    if court and court.get("steps"):
        assert court["interval_minutes"] == 15
        pas = court["steps"][:AROMEPI_MAX]
        for k, s in enumerate(pas):  # `time_utc` est la FIN du pas, les pas se suivent de 900 s sans trou
            assert s["time_utc"] == pas[0]["time_utc"] + 900 * k
    p.ajouter("prev.nb_aromepi", len(pas))
    p.ajouter("prev.aromepi_debut_s", pas[0]["time_utc"] - 900 if pas else 0)
    p.ajouter("prev.aromepi_pas_s", 900 if pas else 0)
    for k, s in enumerate(pas):
        nom = f"prev.aromepi[{k}]"
        p.ajouter(f"{nom}.visibilite", ent(s.get("visibility_m")))
        p.ajouter(f"{nom}.pluie_cent", ou(s.get("rain_mm"), 2))
        p.ajouter(f"{nom}.rafales", ent(s.get("wind_gust_kmh")))
        p.ajouter(f"{nom}.grele_dix", ou(s.get("hail_kg_m2"), 1))
        p.ajouter(f"{nom}.genre", GENRES_AROMEPI.get(s.get("precipitation"), 0))

    # ---------------- type de temps de chaque heure ----------------
    code = [CODE_INCONNU] * SERIE_MAX
    nb_code, origine, source, horaire = 0, 0, 0, 0
    ch = doc.get("code_hourly")  # vigie-api du 10/12/2026 ; absente des captures de ce jour : alors le repli
    if ch and any(v is not None for v in ch["code"]):
        assert ch["interval_minutes"] == 60 and (not nb_serie or (ch["start_utc"] - debut_serie) % 3600 == 0)
        origine = debut_serie if nb_serie else ch["start_utc"]
        dec = (ch["start_utc"] - origine) // 3600
        for k, v in enumerate(ch["code"]):
            i = dec + k
            if 0 <= i < SERIE_MAX:
                code[i] = CODE_INCONNU if v is None else int(v)
                nb_code = i + 1
        source, horaire = 2, min(nb_code, GRAIN_1H_JUSQU_A_H)
    else:  # le code de chaque heure de `hourly` (72 h), puis le code du JOUR pour chaque heure des jours suivants
        if nb_serie or frise:
            origine = debut_serie if nb_serie else heures[frise[0]]["time_utc"]
            for i in frise:
                rang = (heures[i]["time_utc"] - origine) // 3600
                if 0 <= rang < SERIE_MAX:
                    horaire = rang + 1  # jusqu'où `hourly` va, qu'une heure y ait un code ou non
                    if heures[i].get("weather_code") is not None:
                        code[rang] = int(heures[i]["weather_code"])
                        nb_code = rang + 1
            for j in jours[:JOURS_FRISE]:
                if j.get("code") is None:
                    continue
                d0, d1 = bornes(j)
                for rang in range(horaire, SERIE_MAX):
                    t = origine + 3600 * rang
                    if d0 <= t < d1:
                        code[rang] = int(j["code"])
                        nb_code = max(nb_code, rang + 1)
            source = 1 if nb_code else 0
            horaire = min(horaire, nb_code)
    if not nb_code:
        origine = source = horaire = 0
    p.ajouter("prev.serie_code_nb", nb_code)
    p.ajouter("prev.serie_code_debut_s", origine)
    p.ajouter("prev.serie_code_source", source)
    p.ajouter("prev.serie_code_horaire_nb", horaire)
    for i in range(nb_code):
        p.ajouter(f"prev.serie_code[{i}]", code[i])

    # La Lune (vigie-api#279) : les passages qui ont un lever, une culmination et un coucher, dans l'ordre ; le côté éclairé absent
    # est celui d'une Lune croissante (à droite) ou décroissante vue de l'hémisphère du lieu.
    passages = []
    for q in ((doc.get("moon") or {}).get("passes") or [])[:LUNE_MAX]:
        lever, culm, coucher = q.get("rise_utc"), q["transit_utc"], q.get("set_utc")
        if lever is None or coucher is None or not lever < culm < coucher:
            continue
        croissante = bool(q.get("waxing"))
        limbe = q.get("bright_limb_deg")
        limbe = int(limbe) % 360 if limbe is not None else (90 if croissante == (lat_e5 >= 0) else 270)
        passages.append((lever, culm, coucher, ou(q.get("altitude_deg"), 1), fixe(q["illuminated"], 3), limbe,
                         int(croissante)))
    p.ajouter("prev.nb_lune", len(passages))
    for k, (lever, culm, coucher, hauteur, eclairee, limbe, croissante) in enumerate(passages):
        nom = f"prev.lune[{k}]"
        p.ajouter(f"{nom}.lever_s", lever)
        p.ajouter(f"{nom}.culmination_s", culm)
        p.ajouter(f"{nom}.coucher_s", coucher)
        p.ajouter(f"{nom}.hauteur", hauteur)
        p.ajouter(f"{nom}.eclairee", eclairee)
        p.ajouter(f"{nom}.limbe", limbe)
        p.ajouter(f"{nom}.croissante", croissante)
    return p


def nom_montre(fournisseur):
    """Le crédit montré : le service relayé sans les mots que Vigie ajoute pour dire comment elle a eu la météo (« (fallback) »,
    « (stale cache) », lus dans app/collectors/weather.py de vigie_api), où qu'ils soient en fin de nom ; « Vigie » s'il ne reste rien."""
    nom = re.sub(r"(?: \((?:fallback|stale cache)\))+$", "", fournisseur or "")
    return nom or "Vigie"


def inc_litteral(nom, brut):
    quoi = f"// Réponse réelle de Vigie GET /v1/point?…&compact=false ({nom}), voir donnees/LISEZMOI_vigie_point.md.\n"
    lignes = [ENTETE, quoi,
              f"// {len(brut)} octets en {len(cpf.morceaux(brut))} morceau(x) de {cpf.TAILLE_MORCEAU} octets au plus.\n"]
    for m in cpf.morceaux(brut):
        texte = m.decode("utf-8")
        assert ')VIG"' not in texte
        lignes.append(f'R"VIG({texte})VIG",\n')
    return "".join(lignes)


def inc_attendu(nom, plat):
    lignes = [ENTETE, f"// Valeurs attendues pour Vigie {nom} : relecture indépendante, sans rien du noyau.\n",
              f"// {len(plat.v)} lignes : {{valeur, tolérance}} ; rang et nom en commentaire (un test qui échoue rend 10000 + rang).\n"]
    for rang, (champ, valeur, tol) in enumerate(plat.v):
        lignes.append(f"{{{valeur}LL, {tol}LL}}, // {rang} {champ}\n")
    return "".join(lignes)


def sorties():
    index = json.loads((DONNEES / "vigie_point_captures.json").read_text(encoding="utf-8"))
    s = {}
    resume = []
    lieux = [ENTETE, "// {nom, reçu à (UNIX, = server_utc), latitude e5, longitude e5, fuseau, crédit attendu} de chaque capture.\n"]
    for nom in LIEUX:
        m = index[nom]
        brut = (DONNEES / f"vigie_point_{nom}.json").read_bytes()
        doc = json.loads(brut.decode("utf-8"), parse_float=Decimal)
        recu = m["serveur_utc"]
        assert doc["server_utc"] == recu
        s[f"vigie_point_{nom}.inc"] = inc_litteral(nom, brut)
        plat = lire(doc, recu, m["latitude_e5"], m["longitude_e5"], m["fuseau"])
        s[f"attendu_vigie_point_{nom}.inc"] = inc_attendu(nom, plat)
        credit = json.dumps(nom_montre(doc["weather_provider"]), ensure_ascii=False)
        lieux.append(f'{{"{nom}", {recu}LL, {m["latitude_e5"]}, {m["longitude_e5"]}, "{m["fuseau"]}", {credit}}},\n')
        resume.append(f"Vigie {nom} : {len(brut)} octets, {len(plat.v)} valeurs attendues")
    s["lieux_vigie_point.inc"] = "".join(lieux)
    return s, resume


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--verifier", action="store_true")
    a = ap.parse_args()
    fichiers, resume = sorties()
    ok = True
    for nom, texte in fichiers.items():
        chemin = DONNEES / nom
        if a.verifier:
            if not chemin.exists() or chemin.read_bytes().replace(b"\r\n", b"\n") != texte.encode("utf-8"):
                print("PAS À JOUR :", nom)
                ok = False
        else:
            chemin.write_bytes(texte.encode("utf-8"))
    print("\n".join(resume))
    print("vérifié : tout est à jour" if a.verifier and ok else ("écrit" if not a.verifier else "ÉCHEC"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
