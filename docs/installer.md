# Installing Meridien / Installer Méridien

*English first, then « [Version française](#version-française) » below.*

Shared in case it is useful. **No ready-made firmware is published yet**: today you build it yourself. What was really seen, and on which board, is in [compatibilite.md](compatibilite.md).

## What you need

- A **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (the board the author uses every day), with an ESP32-P4 chip of revision **v3.1 or later** (`esptool` shows it and refuses an older one), or an **M5Stack Tab5** **with the ST7121 display only** (the current version is compiled for it, but has not been started on one; the other Tab5 displays get no picture).
- A **2.4 GHz** Wi-Fi network (WPA2 or open). The board's Wi-Fi chip has no 5 GHz.
- A computer with Python and esptool 5 (`pip install esptool`), and a USB data cable.
- To build: [ESP-IDF 5.5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/get-started/index.html), target `esp32p4`.

## Build

From an ESP-IDF terminal, at the root of the repository:

```shell
idf.py -DBOARD=waveshare-7b set-target esp32p4
idf.py -DBOARD=waveshare-7b build
```

For the Tab5, use `-DBOARD=tab5`. When you change board, delete the `sdkconfig` file and the `build` folder first. No Wi-Fi name or password is needed: you type them on the screen.

If you share your own build: put your own contact in `USER_AGENT` (`components/core/include/ecran/meteo_requete_fournisseurs.hpp`; MET Norway and the NWS ask for it), and make the archive with `python tools/emballer.py --carte waveshare-7b --sortie <folder>`. It refuses a firmware that contains a Wi-Fi password, and adds the licence texts.

## Write it on the board

1. **Prepare your way back.** Try a full copy of the flash: `python -m esptool --chip esp32p4 --port PORT read-flash 0 ALL backup.bin`. On the author's 7B this reading always stopped halfway ([details, in French](mesures/7b-materiel.md)). If yours does too, have the installer of the firmware you use now at hand **before** writing: without a copy or an installer, there is no way back. For the 7B, Waveshare publishes [its factory firmware](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-7B/blob/main/firmware/README.md) (not tried by the author).
2. Write Meridien: `idf.py -DBOARD=waveshare-7b -p PORT flash`, or the command of `FLASH.txt` in the archive.
3. To go back with a full copy: `python -m esptool --chip esp32p4 --port PORT write-flash 0 backup.bin`.

**Do not update the small Wi-Fi chip** (the ESP32-C6) for Meridien: the firmware works with the version the author's boards already had, and a failed update of that chip is hard to undo. If Wi-Fi does not start on yours, please open an issue rather than updating it.

## First start

The screen asks for, in order: the language, the Wi-Fi, the town, the display, the assistant (not working yet: choose “Later”), the phone page, then shows a summary. Only the language and the Wi-Fi are needed to go on. The town is Lyon, France, until you choose one.

**What leaves the device**: the network's address and a rounded position (about 5 km) go to Vigie, the author's own weather service, for the weather and the official warnings. You can pick another source or switch the warnings off in the settings. Details: [README](../README.md#licence-and-credits).

## Settings from a phone

1. On the screen: hold the home page, then the wheel, **Settings**. The address of the page and a 6-digit code are shown there.
2. On a phone connected to the same network, open that address and type the code.

The page is plain HTTP, for a home network only: see [SECURITY.md](../SECURITY.md). A new version is written by USB; updating from the page does not exist yet.

---

## Version française

Partagé au cas où cela servirait. **Aucun firmware tout prêt n'est publié pour l'instant** : on le compile soi-même. Ce qui a vraiment été vu, et sur quelle carte, est dans [compatibilite.md](compatibilite.md#version-française).

### Ce qu'il faut

- Une **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (la carte dont l'auteur se sert tous les jours), avec une puce ESP32-P4 de révision **v3.1 ou plus récente** (`esptool` l'affiche et refuse une plus ancienne), ou un **M5Stack Tab5** **à écran ST7121 seulement** (la version actuelle est compilée pour lui, mais n'y a pas été démarrée ; les autres écrans du Tab5 n'ont pas d'image).
- Un réseau Wi-Fi en **2,4 GHz** (WPA2 ou ouvert). La puce Wi-Fi de la carte ne connaît pas le 5 GHz.
- Un ordinateur avec Python et esptool 5 (`pip install esptool`), et un câble USB de données.
- Pour compiler : [ESP-IDF 5.5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/get-started/index.html), cible `esp32p4`.

### Compiler

Dans un terminal ESP-IDF, à la racine du dépôt :

```shell
idf.py -DBOARD=waveshare-7b set-target esp32p4
idf.py -DBOARD=waveshare-7b build
```

Pour le Tab5 : `-DBOARD=tab5`. En changeant de carte, effacer d'abord le fichier `sdkconfig` et le dossier `build`. Aucun nom ni mot de passe de Wi-Fi n'est nécessaire : on les tape sur l'écran.

Pour partager votre propre version : mettez votre contact dans `USER_AGENT` (`components/core/include/ecran/meteo_requete_fournisseurs.hpp` ; MET Norway et le NWS le demandent), et faites l'archive avec `python tools/emballer.py --carte waveshare-7b --sortie <dossier>`. L'outil refuse un firmware qui contient un mot de passe Wi-Fi, et ajoute les textes des licences.

### L'écrire sur la carte

1. **Préparer le retour.** Essayer une copie complète de la flash : `python -m esptool --chip esp32p4 --port PORT read-flash 0 ALL backup.bin`. Sur la 7B de l'auteur, cette lecture s'est toujours arrêtée en route ([détail](mesures/7b-materiel.md)). Si c'est aussi votre cas, avoir sous la main de quoi réinstaller le firmware actuel **avant** d'écrire : sans copie ni installeur, pas de retour possible. Pour la 7B, Waveshare publie [son firmware d'usine](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-7B/blob/main/firmware/README.md) (pas essayé par l'auteur).
2. Écrire Méridien : `idf.py -DBOARD=waveshare-7b -p PORT flash`, ou la commande de `FLASH.txt` dans l'archive.
3. Pour revenir en arrière avec une copie complète : `python -m esptool --chip esp32p4 --port PORT write-flash 0 backup.bin`.

**Ne pas mettre à jour la petite puce Wi-Fi** (l'ESP32-C6) pour Méridien : le firmware marche avec la version que les cartes de l'auteur avaient déjà, et une mise à jour ratée de cette puce se rattrape mal. Si le Wi-Fi ne démarre pas sur la vôtre, ouvrez plutôt une « issue ».

### Premier démarrage

L'écran demande, dans l'ordre : la langue, le Wi-Fi, la ville, l'affichage, l'assistant (ne marche pas encore : choisir « Plus tard »), la page pour téléphone, puis montre un résumé. Seuls la langue et le Wi-Fi sont nécessaires pour avancer. La ville est Lyon tant que vous n'en avez pas choisi une.

**Ce qui sort de l'appareil** : l'adresse de votre connexion et une position arrondie (environ 5 km) partent vers Vigie, le service météo de l'auteur, pour la météo et les vigilances. On peut choisir une autre source ou couper les vigilances dans les réglages. Détail : [README](../README.md#licence-et-crédits).

### Les réglages depuis un téléphone

1. Sur l'écran : appui long sur l'accueil, puis la roue, **Réglages**. L'adresse de la page et un code à 6 chiffres y sont affichés.
2. Sur un téléphone relié au même réseau, ouvrir cette adresse et taper le code.

La page est en HTTP simple, pour un réseau domestique seulement : voir [SECURITY.md](../SECURITY.md#version-française). Une nouvelle version s'écrit par l'USB ; la mise à jour par la page n'existe pas encore.
