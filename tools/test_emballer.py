#!/usr/bin/env python3
"""Contrôle de tools/emballer.py sur des dossiers fabriqués : il doit refuser ce qui ne doit pas sortir du PC.

    python tools/test_emballer.py
"""

import json
import os
import tempfile
import unittest
from pathlib import Path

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

    def decrire(self, version):
        projet = {"target": "esp32p4", "project_version": version}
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

    def test_carte(self):
        self.fabriquer()
        with self.assertRaises(emballer.Refus) as refus:
            emballer.emballer(self.build, "waveshare-7b", self.build / "sortie")
        self.assertIn("waveshare-7b", str(refus.exception))


if __name__ == "__main__":
    unittest.main()
