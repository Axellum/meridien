# Installing Meridien / Installer Méridien

*English first, then « [Version française](#version-française) » below.*

Shared in case it is useful. **No ready-made firmware is published yet**: today you build it yourself. What was really seen, and on which board, is in [compatibilite.md](compatibilite.md).

## What you need

- A **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (the board the author uses every day), with an ESP32-P4 chip of revision **v3.1 or later** (`esptool` shows it and refuses any other), or an **M5Stack Tab5** **with the ST7121 display only** (the current version is compiled for it, but has not been started on one; the other Tab5 displays get no picture).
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

## Plug it in and find the port

These steps are for the 7B, on Windows.

1. **Which socket.** The board has two USB-C sockets, and both can write a firmware ([Waveshare's page](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-7B)). Use the one marked **USB** (“USB 1.1 FS” on that page): the author writes Meridien through it. The other, “USB TO UART”, was used once, for another firmware. The large USB-A socket is not for this.
<!-- PHOTO 1: the edge of the board, both USB-C sockets and their markings readable, cable in the one marked USB. -->
2. **Which port.** Right-click the Start button, open **Device Manager**, then **Ports (COM & LPT)**. Unplug the board and plug it back in: the line that goes away and comes back is the board ([Espressif's method](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/get-started/establish-serial-connection.html)). On the “USB” socket it is usually called “USB Serial Device (COM5)”; the number differs on each computer. Put it in place of `PORT` below, for example `--port COM5`.
<!-- PHOTO 2: screenshot of Device Manager, Ports open, the board's line highlighted. -->
3. **Check.** `python -m esptool --chip esp32p4 --port PORT flash-id` writes nothing, but restarts the board. It shows the chip, its revision and the size of its memory (32 MB on the 7B).

The number can change if you use another socket of the computer.

### If the board does not answer

- **No line appears**: try another cable first, since [some only charge](https://docs.espressif.com/projects/arduino-esp32/en/latest/troubleshooting.html), then another socket of the computer. Windows 10 and 11 install the driver of the “USB” socket by themselves, with an Internet connection ([Espressif](https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_overview/usb_serial_jtag.html)). Still nothing: the firmware on the board may have switched this USB off, so use the download mode below.
- **“Could not open COM5, the port is busy or doesn't exist”**: check the number in Device Manager first. If it is right, another program holds the port (serial monitor, Arduino, another terminal): close it and try again.
- **“Failed to connect”, or the port keeps coming and going**: put the board in download mode by hand. Hold **BOOT**, press **RESET** once, release **BOOT** ([Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/get-started/establish-serial-connection.html)). If that is not enough, unplug the board, hold **BOOT** and plug it back in ([Waveshare](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-7B/Firmware-Flashing)). If a battery is connected, disconnect it too. The screen shows nothing: that is normal. Look at the port number again, then run the command again.
- **Still no answer**: try the other socket, “USB TO UART”. Its port has another number, and Windows may need [its driver](https://www.wch-ic.com/downloads/CH343SER_EXE.html) (CH343).
<!-- PHOTO 3: the BOOT and RESET buttons, each with an arrow. -->
- **Written, but the screen stays black**: press **RESET** once, or unplug the board and plug it back in. After a download mode entered by hand, the chip can [stay in it](https://docs.espressif.com/projects/esptool/en/latest/esp32p4/troubleshooting.html).

These button steps come from the two manufacturers' pages. The author has never needed them for Meridien; installing another firmware from a web page, the first one was not enough once; esptool through the “USB TO UART” socket worked.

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

- Une **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (la carte dont l'auteur se sert tous les jours), avec une puce ESP32-P4 de révision **v3.1 ou plus récente** (`esptool` l'affiche et refuse toute autre puce), ou un **M5Stack Tab5** **à écran ST7121 seulement** (la version actuelle est compilée pour lui, mais n'y a pas été démarrée ; les autres écrans du Tab5 n'ont pas d'image).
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

### Brancher et trouver le port

Ces gestes sont pour la 7B, sous Windows.

1. **Quelle prise.** La carte a deux prises USB-C, et les deux permettent d'écrire un firmware ([page de Waveshare](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-7B)). Prendre celle marquée **USB** (« USB 1.1 FS » sur cette page) : l'auteur écrit Méridien par elle. L'autre, « USB TO UART », a servi une fois, pour un autre firmware. La grande prise USB-A ne sert pas à cela.
<!-- PHOTO 1 : le bord de la carte, les deux prises USB-C et leur marquage lisibles, le câble dans celle marquée USB. -->
2. **Quel port.** Clic droit sur le bouton Démarrer, **Gestionnaire de périphériques**, puis **Ports (COM et LPT)**. Débrancher la carte et la rebrancher : la ligne qui disparaît puis revient est la carte ([méthode d'Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/get-started/establish-serial-connection.html)). Sur la prise « USB », elle s'appelle en général « Périphérique série USB (COM5) » ; le numéro change d'un ordinateur à l'autre. Le mettre à la place de `PORT` plus bas, par exemple `--port COM5`.
<!-- PHOTO 2 : capture du Gestionnaire de périphériques, « Ports » ouvert, la ligne de la carte en évidence. -->
3. **Vérifier.** `python -m esptool --chip esp32p4 --port PORT flash-id` n'écrit rien, mais redémarre la carte. La commande affiche la puce, sa révision et la taille de sa mémoire (32 Mo sur la 7B).

Le numéro peut changer si l'on prend une autre prise de l'ordinateur.

#### Si la carte ne répond pas

- **Aucune ligne n'apparaît** : essayer d'abord un autre câble, car [certains ne font que charger](https://docs.espressif.com/projects/arduino-esp32/en/latest/troubleshooting.html), puis une autre prise de l'ordinateur. Windows 10 et 11 installent seuls le pilote de la prise « USB », avec une connexion à Internet ([Espressif](https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_overview/usb_serial_jtag.html)). Toujours rien : le firmware en place a peut-être coupé cet USB ; passer par le mode téléchargement, ci-dessous.
- **« Could not open COM5, the port is busy or doesn't exist »** : relire d'abord le numéro dans le Gestionnaire de périphériques. S'il est bon, un autre programme tient le port (moniteur série, Arduino, autre terminal) : le fermer et recommencer.
- **« Failed to connect », ou un port qui va et vient** : mettre la carte en mode téléchargement à la main. Tenir **BOOT**, appuyer une fois sur **RESET**, relâcher **BOOT** ([Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/get-started/establish-serial-connection.html)). Si cela ne suffit pas, débrancher la carte, tenir **BOOT** et la rebrancher ([Waveshare](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-7B/Firmware-Flashing)). Si une batterie est branchée, la débrancher aussi. L'écran n'affiche rien : c'est normal. Relire le numéro du port, puis relancer la commande.
- **Toujours pas de réponse** : essayer l'autre prise, « USB TO UART ». Son port a un autre numéro, et Windows peut demander [son pilote](https://www.wch-ic.com/downloads/CH343SER_EXE.html) (CH343).
<!-- PHOTO 3 : les boutons BOOT et RESET, une flèche sur chacun. -->
- **C'est écrit, mais l'écran reste noir** : appuyer une fois sur **RESET**, ou débrancher la carte et la rebrancher. Après un mode téléchargement lancé à la main, la puce peut [y rester](https://docs.espressif.com/projects/esptool/en/latest/esp32p4/troubleshooting.html).

Ces gestes avec les boutons viennent des pages des deux fabricants. L'auteur n'en a jamais eu besoin pour Méridien ; pour un autre firmware installé depuis une page web, le premier n'a pas suffi une fois ; esptool par la prise « USB TO UART » a marché.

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
