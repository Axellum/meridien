#!/usr/bin/env python3
"""Contrôle de tools/emballer.py sur des dossiers fabriqués : il doit refuser ce qui ne doit pas sortir du PC.

    python tools/test_emballer.py
"""

import contextlib
import io
import json
import os
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

import emballer


class Emballer(unittest.TestCase):
    def setUp(self):
        self._dossier = tempfile.TemporaryDirectory()
        self.addCleanup(self._dossier.cleanup)
        self.build = Path(self._dossier.name)

    def fabriquer(self, ssid="", mot_de_passe="", version="v9.9.9", suite=b""):
        entete = self.build / "esp-idf" / "main" / "identifiants_wifi.h"
        entete.parent.mkdir(parents=True, exist_ok=True)
        entete.write_text(
            f'#define MERIDIEN_WIFI_SSID "{ssid}"\n#define MERIDIEN_WIFI_MOT_DE_PASSE "{mot_de_passe}"\n', encoding="utf-8"
        )
        image = bytes(32) + bytes.fromhex("3254cdab") + bytes(12) + version.encode()[:31].ljust(32, b"\0") + suite
        for nom, (chemin, _) in emballer.IMAGES.items():
            fichier = self.build / chemin
            fichier.parent.mkdir(parents=True, exist_ok=True)
            fichier.write_bytes(image if nom == "meridien.bin" else b"\xe9")
        self.decrire(version)
        lignes = ["--flash_mode dio"] + [f"0x{adresse:x} {chemin}" for chemin, adresse in emballer.IMAGES.values()]
        (self.build / "flash_args").write_text("\n".join(lignes) + "\n", encoding="utf-8")

        # La première ligne vient de CMake (nom du projet), pas de nos options.
        cache = f"meridien_IS_TOP_LEVEL:STATIC=ON\nMERIDIEN_MIRE_GRIS:BOOL=OFF\nMERIDIEN_BOITE_NOIRE:BOOL={'ON' if b'boite_noire' in suite else 'OFF'}\n"
        (self.build / "CMakeCache.txt").write_text(cache, encoding="utf-8")
        (self.build / "config").mkdir(exist_ok=True)
        (self.build / "config" / "sdkconfig.json").write_text('{"ESP32P4_REV_MIN_FULL": 301, "ESP32P4_REV_MAX_FULL": 399}', encoding="utf-8")

    def decrire(self, version, carte="bsp_waveshare_7b"):
        projet = {"target": "esp32p4", "project_version": version, "project_path": ".", "build_components": [carte]}
        (self.build / "project_description.json").write_text(json.dumps(projet), encoding="utf-8")

    def refuse(self, extrait, version=None, boite_noire=False):
        with self.assertRaises(emballer.Refus) as refus:
            emballer.controler_firmware(self.build, version, boite_noire)
        self.assertIn(extrait, str(refus.exception))
        return str(refus.exception)

    def test_firmware_propre(self):
        self.fabriquer()
        self.assertEqual(emballer.controler_firmware(self.build, "v9.9.9"), "v9.9.9")

    def test_wifi_compile(self):
        self.fabriquer(ssid="reseau-exemple")
        self.assertNotIn("reseau-exemple", self.refuse("MERIDIEN_WIFI_SSID"))
        self.fabriquer(mot_de_passe="phrase-exemple")
        self.assertNotIn("phrase-exemple", self.refuse("MERIDIEN_WIFI_MOT_DE_PASSE"))

    def test_image_plus_ancienne_que_l_entete(self):
        self.fabriquer()
        os.utime(self.build / "meridien.bin", (1, 1))
        self.refuse("plus ancien")

    def test_version(self):
        self.fabriquer(version="v9.9.9-1-gabc-dirty")
        self.refuse("modifié")
        self.fabriquer()
        self.refuse("demandée", version="v1.0.0")

    def test_version_plus_longue_que_l_image(self):
        longue = "v9.9.9-essai-241224-2110-12-gabcdef0"
        self.fabriquer(version=longue)
        self.assertEqual(emballer.controler_firmware(self.build, longue), longue)
        self.fabriquer(version=longue + "-dirty")
        self.refuse("modifié")

    def test_image_d_une_autre_compilation(self):
        self.fabriquer()
        self.decrire("v9.9.10")
        self.refuse("recompiler")

    def test_adresse(self):
        self.fabriquer()
        arguments = self.build / "flash_args"
        arguments.write_text(arguments.read_text(encoding="utf-8").replace("0x10000 ", "0x20000 "), encoding="utf-8")
        self.refuse("meridien.bin : 0x10000")

    def test_boite_noire(self):
        self.fabriquer(suite=b"boite_noire")
        self.refuse("est compilée")
        self.assertEqual(emballer.controler_firmware(self.build, None, True), "v9.9.9")
        self.fabriquer()
        self.refuse("n'est pas compilée", boite_noire=True)

    def test_dossier_personnel(self):
        # Assemblés ici : écrits d'un bloc, ils seraient refusés par tools/controle_publication.py.
        for debut, trait in ((b"C:", b"\\"), (b"C:", b"/"), (b"", b"/")):
            self.fabriquer(suite=trait.join([debut, b"Users" if debut else b"home", b"quelquun", b"x.c"]))
            self.refuse("dossier personnel")

    def test_composants_lies(self):
        carte = "esp-idf/lwip/liblwip.a(tcp.c.obj)\nesp-idf\\lvgl__lvgl\\liblvgl__lvgl.a(a.obj)\nesp-idf/main/libmain.a(b.obj)"
        self.assertEqual(emballer.composants_lies(carte), ["lvgl__lvgl", "lwip"])

    def test_notices(self):
        a, b, c = (self.build / n for n in "abc")
        a.write_bytes(b"Texte\r\nMIT\r\n")
        b.write_bytes(b"Texte\nMIT\n")
        c.write_bytes(b"Autre\n")
        texte = emballer.notices([("un", a), ("deux", b), ("trois", c)])
        self.assertEqual(texte.count("Texte\nMIT"), 1)
        self.assertIn("un, deux\n", texte)
        self.assertIn("Autre", texte)
        with self.assertRaises(emballer.Refus):
            emballer.notices([("absent", self.build / "absent")])

    def lancer(self, *options, depot="v9.9.9"):
        """Le programme entier, comme à la ligne de commande : (code, message de refus). Licences et dépôt simulés."""
        ligne = ["emballer.py", "--carte", "waveshare-7b", "--build", str(self.build), "--sortie", str(self.build / "sortie")]
        erreurs = io.StringIO()
        with (
            mock.patch("sys.argv", ligne + list(options)),
            mock.patch.object(emballer, "sources_de_licences", return_value=[("Meridien", emballer.RACINE / "LICENSE")]),
            mock.patch.object(emballer, "version_du_depot", return_value=depot),
            contextlib.redirect_stdout(io.StringIO()),
            contextlib.redirect_stderr(erreurs),
        ):
            return emballer.main(), erreurs.getvalue()

    def test_programme_entier(self):
        self.fabriquer()
        self.assertEqual(self.lancer("--version", "v9.9.9"), (0, ""))
        self.assertIn("demandée", self.lancer("--version", "v1.0.0")[1])
        self.assertIn("n'est pas compilée", self.lancer("--boite-noire")[1])
        self.fabriquer(suite=b"boite_noire")
        self.assertIn("est compilée", self.lancer()[1])
        self.assertEqual(self.lancer("--boite-noire"), (0, ""))
        archives = sorted((self.build / "sortie").glob("*.zip"))
        self.assertEqual(
            [a.name for a in archives], ["meridien-v9.9.9-waveshare-7b-boite-noire.zip", "meridien-v9.9.9-waveshare-7b.zip"]
        )
        with zipfile.ZipFile(archives[1]) as z:
            noms = {Path(n).name for n in z.namelist()}
            mode = z.read("meridien-v9.9.9-waveshare-7b/FLASH.txt").decode("utf-8")
        self.assertEqual(noms, {*emballer.IMAGES, "FLASH.txt", "LICENCES.txt", "THIRD_PARTY.md"})
        self.assertIn("v3.1 to v3.99", mode)
        for nom, (_, adresse) in emballer.IMAGES.items():
            self.assertIn(f"0x{adresse:x} {nom}", mode)

    def test_depot_change_depuis_la_compilation(self):
        self.fabriquer()
        self.assertIn("recompiler", self.lancer(depot="v9.9.9-dirty")[1])
        self.assertEqual(self.lancer(depot=None), (0, ""))  # sources sans git

    def test_version_du_depot(self):
        self.assertIsNone(emballer.version_du_depot(self.build / "absent"))
        fichier = self.build / "source"
        fichier.write_text("a", encoding="utf-8")
        identite = ["-c", "user.name=essai", "-c", "user.email=essai@example.org", "-c", "commit.gpgsign=false"]
        # Dans un crochet de commit, git impose son dépôt par des variables GIT_* : elles ne doivent pas atteindre celui-ci.
        propre = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        with mock.patch.dict(os.environ, propre, clear=True):
            for suite in (["init", "-q"], ["add", "source"], [*identite, "commit", "-q", "-m", "a"], ["tag", "v9.9.9"]):
                subprocess.run(["git", "-C", str(self.build), *suite], check=True, capture_output=True)
            self.assertEqual(emballer.version_du_depot(self.build), "v9.9.9")
            fichier.write_text("b", encoding="utf-8")
            self.assertEqual(emballer.version_du_depot(self.build), "v9.9.9-dirty")

    def test_firmware_d_essai(self):
        for option in ("MERIDIEN_MIRE_GRIS:BOOL=ON", "MERIDIEN_BANC_TLS:UNINITIALIZED=1", "WS7B_ESSAI_AUDIO:STRING=1", "TAB5_AUTOTEST_EXPANDEUR:X=2"):
            self.fabriquer()
            (self.build / "CMakeCache.txt").write_text(f"X:BOOL=ON\n{option}\n", encoding="utf-8")
            self.refuse(option.split(":")[0])

    def test_carte(self):
        self.fabriquer()
        self.decrire("v9.9.9", carte="bsp_tab5")
        with self.assertRaises(emballer.Refus) as refus:
            emballer.emballer(self.build, "waveshare-7b", self.build / "sortie")
        self.assertIn("waveshare-7b", str(refus.exception))


if __name__ == "__main__":
    unittest.main()
