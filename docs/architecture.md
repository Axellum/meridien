# Architecture

## English · [Français](#version-française)

---

### Layers

```
  settings page (HTML/CSS/JS, embedded in the firmware)       web/app/
                │  REST, 6-digit code           docs/api-reglages.md
  application: screens, Wi-Fi, weather, web server            main/
                │
  pure core: rules, parsing, texts. No ESP-IDF include        components/core/
                │
  board interface, plain C                                    components/board_api/
        ┌───────┴────────┐
  bsp_waveshare_7b     bsp_tab5                               components/bsp_*/ + boards/*/
                │
  ESP-IDF 5.5.5 · LVGL 9.5 · ESP32-P4, ESP32-C6 for the Wi-Fi
```

What holds it together:

- **The core decides, the application carries it out.** Everything that can be wrong without a board (which hour is wet, what a warning says, when to ask again) is in the core and tested on a PC.
- **One board = one folder.** No `if (tab5)` in the application.
- **Every colour is a role of the palette, every text goes through the translation table** (`i18n/`).
- No secret in the repository, in the logs or on the page: a key is written, never read back.

### Where things are

| Folder | Content |
|---|---|
| `main/ui_principal*.cpp`, `ui_frises.cpp` | the home screen and its friezes |
| `main/ui_*.cpp` | one file per page: 72 hours, 14 days, one day, sea, warnings, details, sources, settings, guided set-up, wheel |
| `main/*_client.cpp`, `*_etat.cpp` | who fetches a piece of data, and who keeps it: weather, warnings, sea, climate |
| `main/reseau.cpp`, `http_commun.cpp`, `verrou_tls.cpp` | Wi-Fi, HTTPS requests, one encrypted connection at a time |
| `main/serveur_web.cpp`, `appairage.cpp` | the settings page and its code |
| `components/core/include/ecran/` | the core: one header per subject |
| `components/bsp_*/`, `boards/*/` | drivers; partitions and chip settings of a board |
| `test/host/` | tests of the core, and `controle_*.py`, which compare the core with the rest of the repository |
| `web/` | settings page, fake device, browser tests |
| `tools/` | build launcher, checks, renders of the screens on a PC, archive to share |

### Path of the weather

The place chosen in the settings is rounded, then sent to Vigie (`/v1/point`), or to the service picked by the user. If Vigie does not answer, Open-Meteo does. The answer is parsed by the core, kept in PSRAM and in the flash (so the screen is not empty after a restart), and the screens read it from there: no screen waits for the network. Decisions: [0031](decisions/0031-vigie-source-meteo-de-l-ecran.md), [0047](decisions/0047-la-position-envoyee-est-le-noeud.md).

### Memory

The 7B runs its code from PSRAM and has two full frame buffers there ([0028](decisions/0028-7b-code-en-psram-et-cache-l2-256-ko.md), [0030](decisions/0030-7b-deux-tampons-d-image-synchronises.md)). The scarce resource is the **internal** RAM, above all during an encrypted connection: hence one at a time.

### Partitions

Two application slots of 4 MB, then the settings (`nvs`), on both boards: `boards/<board>/partitions.csv`. The second slot is there for updates over the network, which are not written yet. Chip settings live in `boards/<board>/sdkconfig.defaults.board`; after changing them, delete `sdkconfig` and run `set-target` again.

---

## Version Française

---

### Les couches

```
  page de réglages (HTML/CSS/JS, embarquée dans le firmware)  web/app/
                │  REST, code à 6 chiffres      docs/api-reglages.md
  application : écrans, Wi-Fi, météo, serveur web             main/
                │
  noyau pur : règles, lecture, textes. Aucun include ESP-IDF  components/core/
                │
  interface de carte, C simple                                components/board_api/
        ┌───────┴────────┐
  bsp_waveshare_7b     bsp_tab5                               components/bsp_*/ + boards/*/
                │
  ESP-IDF 5.5.5 · LVGL 9.5 · ESP32-P4, ESP32-C6 pour le Wi-Fi
```

Ce qui tient l'ensemble :

- **Le noyau décide, l'application exécute.** Tout ce qui peut être faux sans carte (quelle heure est mouillée, ce que dit une vigilance, quand redemander) est dans le noyau et testé sur PC.
- **Une carte = un dossier.** Aucun `if (tab5)` dans l'application.
- **Chaque couleur est un rôle de la palette, chaque texte passe par la table de traduction** (`i18n/`).
- Aucun secret dans le dépôt, les journaux ou la page : une clé s'écrit, ne se relit jamais.

### Où sont les choses

| Dossier | Contenu |
|---|---|
| `main/ui_principal*.cpp`, `ui_frises.cpp` | l'accueil et ses frises |
| `main/ui_*.cpp` | un fichier par page : 72 heures, 14 jours, un jour, mer, vigilances, détails, sources, réglages, installation guidée, roue |
| `main/*_client.cpp`, `*_etat.cpp` | qui va chercher une donnée, et qui la garde : météo, vigilances, mer, climat |
| `main/reseau.cpp`, `http_commun.cpp`, `verrou_tls.cpp` | Wi-Fi, requêtes HTTPS, une seule connexion chiffrée à la fois |
| `main/serveur_web.cpp`, `appairage.cpp` | la page de réglages et son code |
| `components/core/include/ecran/` | le noyau : un en-tête par sujet |
| `components/bsp_*/`, `boards/*/` | pilotes ; partitions et réglages de puce d'une carte |
| `test/host/` | tests du noyau, et `controle_*.py`, qui comparent le noyau au reste du dépôt |
| `web/` | page de réglages, faux appareil, essais au navigateur |
| `tools/` | lanceur de compilation, contrôles, rendus des écrans sur PC, archive à partager |

### Le chemin de la météo

Le lieu choisi dans les réglages est arrondi, puis envoyé à Vigie (`/v1/point`), ou au service choisi. Si Vigie ne répond pas, c'est Open-Meteo. La réponse est lue par le noyau, gardée en PSRAM et en flash (l'écran n'est pas vide après un redémarrage), et les écrans la lisent là : aucun écran n'attend le réseau. Décisions : [0031](decisions/0031-vigie-source-meteo-de-l-ecran.md), [0047](decisions/0047-la-position-envoyee-est-le-noeud.md).

### La mémoire

La 7B exécute son code depuis la PSRAM et y garde deux images complètes ([0028](decisions/0028-7b-code-en-psram-et-cache-l2-256-ko.md), [0030](decisions/0030-7b-deux-tampons-d-image-synchronises.md)). Ce qui est rare, c'est la RAM **interne**, surtout pendant une connexion chiffrée : d'où une seule à la fois.

### Partitions

Deux emplacements d'application de 4 Mo, puis les réglages (`nvs`), sur les deux cartes : `boards/<carte>/partitions.csv`. Le second emplacement attend la mise à jour par le réseau, pas encore écrite. Les réglages de puce sont dans `boards/<carte>/sdkconfig.defaults.board` ; après les avoir changés, effacer `sdkconfig` et relancer `set-target`.
