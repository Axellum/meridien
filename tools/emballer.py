#!/usr/bin/env python3
"""Prépare l'archive qu'une autre personne peut installer : quatre images, commande de flash, notices de licences, sommes.

    python tools/emballer.py --carte waveshare-7b --sortie <dossier>              # lit build/
    python tools/emballer.py --carte tab5 --build <build> --sortie <dossier>

Ne publie rien et n'écrit que dans --sortie. Refuse d'emballer (code 1) si :
  - un réseau Wi-Fi est compilé dans le firmware (il serait lisible en clair par tous) ;
  - la version est celle d'un dépôt modifié (« -dirty »), n'est plus celle du dépôt, ou ne correspond pas à --version ;
  - une image n'est pas à l'adresse que la compilation prévoit (build/flash_args) ;
  - le firmware contient la boîte noire de mesure (sauf --boite-noire, qui la met dans le nom) ou un autre essai ;
  - une image contient le chemin d'un dossier personnel ;
  - une bibliothèque liée n'a pas de texte de licence trouvé.
Les notices sont celles des bibliothèques que l'éditeur de liens a vraiment prises (lues dans build/meridien.map).
"""

import argparse
import hashlib
import json
import re
import subprocess
import sys
import zipfile
from pathlib import Path

RACINE = Path(__file__).resolve().parents[1]
CARTES = {"tab5": "m5stack-tab5", "waveshare-7b": "waveshare-7b"}
# Nom dans l'archive -> (chemin dans build/, adresse en flash).
IMAGES = {
    "bootloader.bin": ("bootloader/bootloader.bin", 0x2000),
    "partition-table.bin": ("partition_table/partition-table.bin", 0x8000),
    "ota_data_initial.bin": ("ota_data_initial.bin", 0x9000),
    "meridien.bin": ("meridien.bin", 0x10000),
}
MOTIF_LICENCE = re.compile(r"^(licen[cs]e|copying|notice|copyright)([._-].*)?$", re.IGNORECASE)
MOTIF_DOSSIER_PERSONNEL = re.compile(rb"(?:[A-Za-z]:[\\/]+Users[\\/]|/home/|/Users/)[^\\/\x00]+[\\/]", re.IGNORECASE)
# Options de compilation réservées aux essais (main/ et components/bsp_*/CMakeLists.txt), à toute valeur que CMake ne lit pas « faux ».
MOTIF_ESSAI = re.compile(
    r"^(MERIDIEN_\w+|(?:WS7B|TAB5)_(?:AUTOTEST|ESSAI)\w*):\w+=(?!(?i:0|OFF|NO|FALSE|N|IGNORE|(?:.*-)?NOTFOUND)?$)", re.MULTILINE
)
A_NOUS = {"main", "core", "board_api", "bsp_tab5", "bsp_waveshare_7b"}


class Refus(Exception):
    """Ce firmware ne doit pas sortir du PC, ou il manque une pièce."""


def version_de_l_image(image):
    """Version écrite par ESP-IDF dans l'en-tête de l'application (esp_app_desc_t, à 32 octets du début)."""
    if image[32:36] != bytes.fromhex("3254cdab"):
        raise Refus("meridien.bin : en-tête d'application ESP-IDF introuvable")
    return image[48:80].split(b"\0")[0].decode("utf-8")


def controler_firmware(build, version_voulue, boite_noire=False):
    """Rend la version, ou refuse."""
    entete = build / "esp-idf" / "main" / "identifiants_wifi.h"
    texte = entete.read_text(encoding="utf-8")
    for nom in ("MERIDIEN_WIFI_SSID", "MERIDIEN_WIFI_MOT_DE_PASSE"):
        if not re.search(rf'^#define {nom} ""\s*$', texte, re.MULTILINE):  # la valeur n'est jamais affichée
            raise Refus(f"{nom} n'est pas vide : un Wi-Fi est compilé dans ce firmware")
    binaire = build / "meridien.bin"
    if binaire.stat().st_mtime < entete.stat().st_mtime:
        raise Refus("meridien.bin est plus ancien que identifiants_wifi.h : recompiler avant d'emballer")
    image = binaire.read_bytes()
    # L'image ne garde que 31 caractères : une fin « -dirty » peut y manquer, donc la version entière vient du projet.
    version = json.loads((build / "project_description.json").read_text(encoding="utf-8"))["project_version"]
    if version_de_l_image(image) != version[:31]:
        raise Refus(f"version {version_de_l_image(image)} dans le firmware, {version} dans le projet : recompiler")
    if "dirty" in version:
        raise Refus(f"version {version} : dépôt modifié au moment de la compilation")
    if version_voulue and version != version_voulue:
        raise Refus(f"version {version} dans le firmware, {version_voulue} demandée")
    if (b"boite_noire" in image) != boite_noire:
        presence = "n'est pas" if boite_noire else "est"
        raise Refus(f"la boîte noire de mesure {presence} compilée (MERIDIEN_BOITE_NOIRE)")
    essais = set(MOTIF_ESSAI.findall((build / "CMakeCache.txt").read_text(encoding="utf-8"))) - {"MERIDIEN_BOITE_NOIRE"}
    if essais:
        raise Refus(f"firmware d'essai : {', '.join(sorted(essais))}")
    prevues = (build / "flash_args").read_text(encoding="utf-8").replace("\\", "/").splitlines()
    for nom, (chemin, adresse) in IMAGES.items():
        if f"0x{adresse:x} {chemin}" not in prevues:
            raise Refus(f"{nom} : 0x{adresse:x} n'est pas l'adresse prévue par la compilation (flash_args)")
    for nom, (chemin, _) in IMAGES.items():
        if MOTIF_DOSSIER_PERSONNEL.search((build / chemin).read_bytes()):
            raise Refus(f"{nom} contient le chemin d'un dossier personnel")
    return version


def version_du_depot(dossier):
    """La version qu'ESP-IDF calculerait maintenant (même commande), ou None hors d'un dépôt git."""
    commande = ["git", "-C", str(dossier), "describe", "--always", "--tags", "--dirty"]
    try:
        return subprocess.run(commande, capture_output=True, check=True, encoding="utf-8").stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def composants_lies(carte_liens):
    """Composants (« lwip », « lvgl__lvgl »…) dont au moins un objet est dans le firmware, d'après meridien.map."""
    trouves = re.findall(r"esp-idf[/\\]([^/\\\s]+)[/\\]lib[^/\\\s]+\.a\(", carte_liens)
    return sorted(set(trouves) - A_NOUS)


def textes_de(dossier, profondeur):
    motifs = ["/".join(["*"] * n) for n in range(1, profondeur + 1)]
    return sorted({f for m in motifs for f in dossier.glob(m) if f.is_file() and MOTIF_LICENCE.match(f.name)})


def sources_de_licences(build):
    """Liste (nom affiché, fichier) : une ligne par texte à livrer."""
    projet = json.loads((build / "project_description.json").read_text(encoding="utf-8"))
    idf = Path(projet["idf_path"])
    compilateur = Path(projet["c_compiler"]).resolve().parents[1]
    paquets = Path(projet["project_path"]) / "managed_components"  # ceux de CE firmware
    sources = [
        ("Meridien", RACINE / "LICENSE"),
        ("ESP-IDF", idf / "LICENSE"),
        ("ESP-IDF, third-party code", idf / "docs" / "en" / "COPYRIGHT.rst"),
        ("Roboto Bold (modified subset)", RACINE / "main" / "assets" / "OFL.txt"),
        ("Material Design Icons (modified subset)", RACINE / "main" / "assets" / "Apache-2.0.txt"),
        ("posix_tz_db", RACINE / "components" / "core" / "outils" / "posix_tz_db" / "LICENSE"),
    ]
    for nom in composants_lies((build / "meridien.map").read_text(encoding="utf-8", errors="replace")):
        if "__" in nom:
            # LVGL livre des dizaines de polices et de bibliothèques non liées : les siennes sont nommées plus bas.
            textes = textes_de(paquets / nom, 1 if nom == "lvgl__lvgl" else 3)
            if not textes:
                raise Refus(f"{nom} : aucun texte de licence dans le paquet")
            sources += [(nom.replace("__", "/"), t) for t in textes]
        else:
            sources += [(f"ESP-IDF, {nom}", t) for t in textes_de(idf / "components" / nom, 3)]
            if nom == "heap":  # son allocateur TLSF (BSD-3-Clause) n'a qu'une mention SPDX, sans texte
                sources.append(("TLSF allocator (ESP-IDF heap)", RACINE / "tools" / "licences" / "tlsf.txt"))
    lvgl = paquets / "lvgl__lvgl"
    polices = lvgl / "scripts" / "built_in_font" / "font_license"
    sources += [
        ("LVGL, stb_truetype (TinyTTF)", lvgl / "src" / "libs" / "tiny_ttf" / "LICENSE.txt"),
        ("LVGL, Montserrat font", polices / "Montserrat" / "OFL.txt"),
        ("LVGL, Font Awesome 5 symbols", polices / "FontAwesome5" / "LICENSE.txt"),
    ]
    # libgcc et libstdc++ : GPLv3 avec l'exception qui permet de les lier à tout programme.
    for nom in ("COPYING.RUNTIME", "COPYING3"):
        trouve = sorted((compilateur / "share" / "licenses").glob(f"gcc/{nom}"))
        sources += [("GCC runtime libraries (libgcc, libstdc++)", trouve[0] if trouve else Path(nom))]
    return sources


def notices(sources):
    """Un seul texte ; deux textes identiques n'y sont écrits qu'une fois, avec tous les noms qu'ils couvrent."""
    groupes = {}
    for nom, fichier in sources:
        if not fichier.is_file():
            raise Refus(f"{nom} : texte de licence introuvable ({fichier.name})")
        texte = fichier.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n").strip("\n")
        cle = " ".join(texte.split())
        noms, _ = groupes.setdefault(cle, ([], texte))
        if nom not in noms:
            noms.append(nom)
    trait = "=" * 100
    debut = (
        "Licences of the code and fonts inside this firmware. Details and data sources: THIRD_PARTY.md.\n"
        "ESP-IDF components not named below are under the ESP-IDF licence (Apache-2.0) or listed in its COPYRIGHT.rst.\n"
    )
    return debut + "".join(
        f"\n{trait}\n{', '.join(noms)}\n{trait}\n\n{texte}\n" for noms, texte in groupes.values()
    )


def mode_d_emploi(version, nom_carte, build):
    options = (build / "flash_args").read_text(encoding="utf-8").splitlines()[0].replace("_", "-").strip()
    reglages = json.loads((build / "config" / "sdkconfig.json").read_text(encoding="utf-8"))
    puce_min, puce_max = ("v{}.{}".format(*divmod(reglages[f"ESP32P4_REV_{m}_FULL"], 100)) for m in ("MIN", "MAX"))
    images = " ".join(f"0x{adresse:x} {nom}" for nom, (_, adresse) in IMAGES.items())
    commande = f"python -m esptool --chip esp32p4 --port PORT write-flash {options} {images}"
    sauvegarde = "python -m esptool --chip esp32p4 --port PORT read-flash 0 ALL backup.bin"
    return f"""Meridien {version}, {nom_carte}

EN  For an ESP32-P4 chip of revision {puce_min} to {puce_max}; esptool shows the revision and refuses any other.
FR  Pour une puce ESP32-P4 de revision {puce_min} a {puce_max} ; esptool l'affiche et refuse toute autre puce.

EN  Needs esptool 5 (pip install esptool). Replace PORT with your serial port. Run from this folder.
    Back up the board first. On some boards this reading stops halfway: then keep at hand the
    installer of the firmware you have now, before you write anything.
FR  Il faut esptool 5 (pip install esptool). Remplacer PORT par le port serie. Lancer depuis ce dossier.
    Sauvegarder la carte d'abord. Sur certaines cartes la lecture s'arrete en route : avoir alors
    sous la main de quoi reinstaller le firmware actuel, avant d'ecrire quoi que ce soit.

    {sauvegarde}

EN  Then write Meridien (the settings area is not touched) :
FR  Puis ecrire Meridien (la zone des reglages n'est pas touchee) :

    {commande}

EN  No Wi-Fi is built in: the screen asks for the language, the network (2.4 GHz) and the town at first start.
FR  Aucun Wi-Fi n'est compile dedans : l'ecran demande la langue, le reseau (2,4 GHz) et la ville au premier demarrage.
"""


def emballer(build, carte, sortie, version_voulue=None, boite_noire=False):
    projet = json.loads((build / "project_description.json").read_text(encoding="utf-8"))
    if projet.get("target") != "esp32p4":
        raise Refus(f"cible {projet.get('target')} : ce n'est pas un ESP32-P4")
    if f"bsp_{carte.replace('-', '_')}" not in projet.get("build_components", []):
        raise Refus(f"ce dossier de construction n'est pas celui de la carte {carte}")
    version = controler_firmware(build, version_voulue, boite_noire)
    # La version est figée à la configuration de CMake : un fichier modifié ou un commit fait depuis ne la change pas.
    if version_du_depot(projet["project_path"]) not in (None, version):
        raise Refus(f"version {version} : le dépôt a changé depuis la compilation, recompiler")
    dossier = f"meridien-{version}-{CARTES[carte]}" + ("-boite-noire" if boite_noire else "")
    contenu = {nom: (build / chemin).read_bytes() for nom, (chemin, _) in IMAGES.items()}
    contenu["FLASH.txt"] = mode_d_emploi(version, CARTES[carte], build).encode("utf-8")
    contenu["LICENCES.txt"] = notices(sources_de_licences(build)).encode("utf-8")
    contenu["THIRD_PARTY.md"] = (RACINE / "THIRD_PARTY.md").read_bytes()
    sortie.mkdir(parents=True, exist_ok=True)
    archive = sortie / f"{dossier}.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
        for nom, octets in contenu.items():
            # Date fixe : deux emballages des mêmes images donnent les mêmes octets.
            z.writestr(zipfile.ZipInfo(f"{dossier}/{nom}", (1980, 1, 1, 0, 0, 0)), octets, zipfile.ZIP_DEFLATED)
    return archive


def ecrire_sommes(sortie):
    lignes = [f"{hashlib.sha256(z.read_bytes()).hexdigest()}  {z.name}" for z in sorted(sortie.glob("meridien-*.zip"))]
    (sortie / "SHA256SUMS.txt").write_text("\n".join(lignes) + "\n", encoding="utf-8", newline="\n")
    return lignes


def main():
    lecteur = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    lecteur.add_argument("--carte", required=True, choices=sorted(CARTES))
    lecteur.add_argument("--build", type=Path, default=RACINE / "build")
    lecteur.add_argument("--sortie", type=Path, required=True)
    lecteur.add_argument("--version", help="refuse si le firmware porte une autre version")
    lecteur.add_argument("--boite-noire", action="store_true", help="firmware d'essai qui contient la boîte noire de mesure")
    options = lecteur.parse_args()
    try:
        archive = emballer(options.build, options.carte, options.sortie, options.version, options.boite_noire)
    except (Refus, OSError) as erreur:
        print(f"REFUS : {erreur}", file=sys.stderr)
        return 1
    print(f"{archive.name} : {archive.stat().st_size} octets")
    print("\n".join(ecrire_sommes(options.sortie)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
