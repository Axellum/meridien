# Meridien

## English · [Français](#version-française)

---

A weather screen for the ESP32-P4 that works **on its own**: no Home Assistant, no ESPHome, no phone app. Native **ESP-IDF + LVGL 9** firmware. The name: the meridian fixes the time and the place, which is what the screen shows.

A personal project, shared in case it is useful to someone, built with the help of AI: the author sets the goals and judges the result on the real screen. It is a sibling of the [Tab5 project (ESPHome)](https://github.com/Axellum/M5-Tab5-ESPHome-LVGL). Its page on the author's site: [auxfilsdesidees.fr/en/meridien](https://auxfilsdesidees.fr/en/meridien/).

**To put it on your own board: [docs/installer.md](docs/installer.md).** You build it yourself: no ready-made firmware is published yet.

## Status

As of 22/12/2026. The interface is frozen for now: **fixes only**, no new page and no new weather source.

- **Runs every day on the author's Waveshare 7B** (ESP32-P4-WIFI6-Touch-LCD-7B, 1024 × 600): time and date, the weather now, a frieze of the hours and one of the days, 72-hour and 14-day pages, rain slice by slice, sun and moon, official warnings, a sea page, settings on the screen and from a phone.
- **M5Stack Tab5** (1280 × 720): the project started on it. The current version is compiled for it at each change but **has not been started on one**.
- **Weather** from Vigie, the author's own service, by default; Open-Meteo, MET Norway or the NWS if you choose them.
- **Known problem on the 7B**: a few times a day the panel turns white for about one frame. It misses a frame when an interrupt comes too late; a fix was tried on the board on 22/12/2026 and is under observation ([details, in French](docs/mesures/flash-blanc-7b.md)).
- **Not there**: the voice assistant (only its logic exists, tested on a PC), calendars, updating over the network. The sound has not been tried on the 7B.
- **Languages**: seven. Six were written by an AI and have not been reviewed by a native speaker ([i18n/README.md](i18n/README.md)).
- **Security limits** ([SECURITY.md](SECURITY.md)): Wi-Fi password and settings are kept in the flash **without encryption**; the settings page is plain local HTTP behind a 6-digit code.

Which function was seen on which board: [docs/compatibilite.md](docs/compatibilite.md).

## Where to read

| I want to… | |
|---|---|
| install it on my board | [docs/installer.md](docs/installer.md) |
| know what works where | [docs/compatibilite.md](docs/compatibilite.md) |
| understand the code | [docs/architecture.md](docs/architecture.md), then the [decisions](docs/decisions/README.md) |
| start my own ESP32 screen from it | [docs/reprendre-le-projet.md](docs/reprendre-le-projet.md) |
| fix a symptom | [docs/depannage.md](docs/depannage.md) |
| contribute | [CONTRIBUTING.md](CONTRIBUTING.md), [docs/outils.md](docs/outils.md), [AGENTS.md](AGENTS.md) for AI agents |
| everything else | [docs/README.md](docs/README.md) |

## Build and test

Building and flashing: [docs/installer.md](docs/installer.md). On the author's PC, `.\tools\idf.ps1` wraps `idf.py` (PowerShell, never Git Bash).

The core is tested on a PC, without a board ([docs/outils.md](docs/outils.md)):

```shell
python test/host/lancer.py          # must display the mode « complet (compilé + exécuté) »
python web/tests/parcours.py        # the settings page, against a fake device
```

A build that succeeds or a green test does not prove that the screen shows the right thing: only the board does.

## Licence and credits

- Code: [MIT licence](LICENSE). Third-party components and their licences: [THIRD_PARTY.md](THIRD_PARTY.md).
- **Weather data by [Open-Meteo.com](https://open-meteo.com/)**, under the [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) licence. Open-Meteo's free API is for non-commercial use only ([ADR-0003](docs/decisions/0003-reglages-par-page-web-et-meteo-open-meteo.md)). With the « Automatique » source (the default) the weather comes from **Vigie**, the author's own service, which relays Météo-France (Licence Ouverte 2.0) in France and its overseas territories and Open-Meteo elsewhere; the credit names that service, « via Vigie », and Open-Meteo answers directly when Vigie does not ([ADR-0031](docs/decisions/0031-vigie-source-meteo-de-l-ecran.md)). When you pick them as the source, the device reads **MET Norway** (api.met.no; CC BY 4.0 and NLOD 2.0, data adapted) or the **NWS** (api.weather.gov; open data, not approved or sponsored by the NWS) itself, and shows the credit of the service that really gave the weather ([ADR-0014](docs/decisions/0014-met-norway-et-nws-comme-sources.md), [THIRD_PARTY.md](THIRD_PARTY.md)).
- **What leaves the device, and whose terms apply.** To show the weather, the device calls Vigie (« Automatique » source, below), Open-Meteo, MET Norway or the NWS over HTTPS: each of these services sees the IP address of your connection and a rounded position of the place you chose, never the exact one: two decimals (about 1 km) for Open-Meteo, MET Norway and the NWS, the node of Vigie's 0.05° forecast grid (about 5 km) for Vigie ([ADR-0047](docs/decisions/0047-la-position-envoyee-est-le-noeud.md)); the exact position stays on the device, and the serial log writes no coordinate. Two more services see that IP address. **Vigie** (`vigie.auxfilsdesidees.fr`, the author's own service) receives that node and the screen language every 15 minutes by default, and the node once a day for the climate normals, because the official alerts are **on by default** (switch them off, or set another address, in the settings: [api-reglages.md §14](docs/api-reglages.md#14-official-alerts-vigie)); with the « Automatique » weather source (the default) it also receives that position every 10 minutes for the weather, alerts on or off (choose another weather source to avoid it, [ADR-0031](docs/decisions/0031-vigie-source-meteo-de-l-ecran.md)); once you choose a sea spot, it also receives the spot's identifier and your wind range (§15), and the device downloads its list of spots when you open « Add a spot » on the screen. **Open-Meteo's geocoding service** (`geocoding-api.open-meteo.com`) receives the text you type in the city search, with the screen language. MET Norway's terms of service leave the confidentiality of users' personal data to the developer of the app, and say that a human in authority must read and accept them before the service is used (<https://api.met.no/doc/TermsOfService>, read 2026-11-08): **whoever builds and runs this firmware accepts them for their own devices**. The `User-Agent` sent to MET Norway and the NWS names this repository (`github.com/Axellum/meridien`) as the contact; if you redistribute a binary or run many devices, put your own contact in it (`USER_AGENT` in `components/core/include/ecran/meteo_requete_fournisseurs.hpp`).

---

## Version Française

---

Un écran météo pour ESP32-P4 qui marche **tout seul** : ni Home Assistant, ni ESPHome, ni appli de téléphone. Firmware natif **ESP-IDF + LVGL 9**. Le nom : le méridien fixe l'heure et le lieu, ce que l'écran affiche.

Un projet personnel, partagé au cas où il servirait à quelqu'un, fait avec l'aide de l'IA : l'auteur fixe les objectifs et juge le résultat sur l'écran réel. C'est un voisin du [projet Tab5 (ESPHome)](https://github.com/Axellum/M5-Tab5-ESPHome-LVGL). Sa page sur le site de l'auteur : [auxfilsdesidees.fr/meridien](https://auxfilsdesidees.fr/meridien/).

**Pour le mettre sur votre carte : [docs/installer.md](docs/installer.md#version-française).** On le compile soi-même : aucun firmware tout prêt n'est publié pour l'instant.

## État

Au 22/12/2026. L'interface est figée pour le moment : **corrections seulement**, ni nouvelle page ni nouvelle source météo.

- **Tourne tous les jours sur la Waveshare 7B de l'auteur** (ESP32-P4-WIFI6-Touch-LCD-7B, 1024 × 600) : heure et date, temps qu'il fait, une frise des heures et une des jours, pages « 72 heures » et « 14 jours », pluie tranche par tranche, soleil et lune, vigilances officielles, une page mer, réglages à l'écran et depuis un téléphone.
- **M5Stack Tab5** (1280 × 720) : le projet a commencé dessus. La version actuelle est compilée pour lui à chaque changement mais **n'y a pas été démarrée**.
- **Météo** de Vigie, le service de l'auteur, par défaut ; Open-Meteo, MET Norway ou le NWS si vous les choisissez.
- **Défaut connu sur la 7B** : quelques fois par jour, la dalle passe au blanc pendant environ une image. La cause n'est pas prouvée ([ce qu'on sait, et l'essai suivant](docs/mesures/flash-blanc-7b.md)).
- **Pas là** : l'assistant vocal (seule sa logique existe, testée sur PC), les calendriers, la mise à jour par le réseau. Le son n'a pas été essayé sur la 7B.
- **Langues** : sept. Six ont été écrites par une IA et n'ont été relues par aucune personne de langue maternelle ([i18n/README.md](i18n/README.md)).
- **Limites de sécurité** ([SECURITY.md](SECURITY.md#version-française)) : mot de passe Wi-Fi et réglages gardés dans la flash **sans chiffrement** ; page de réglages en HTTP local simple, derrière un code à 6 chiffres.

Quelle fonction a été vue sur quelle carte : [docs/compatibilite.md](docs/compatibilite.md#version-française).

## Où lire

| Je veux… | |
|---|---|
| l'installer sur ma carte | [docs/installer.md](docs/installer.md#version-française) |
| savoir ce qui marche, et où | [docs/compatibilite.md](docs/compatibilite.md#version-française) |
| comprendre le code | [docs/architecture.md](docs/architecture.md#version-française), puis les [décisions](docs/decisions/README.md) |
| partir de ce code pour mon écran ESP32 | [docs/reprendre-le-projet.md](docs/reprendre-le-projet.md#version-française) |
| corriger un symptôme | [docs/depannage.md](docs/depannage.md#version-française) |
| contribuer | [CONTRIBUTING.md](CONTRIBUTING.md), [docs/outils.md](docs/outils.md), [AGENTS.md](AGENTS.md) pour les agents IA |
| tout le reste | [docs/README.md](docs/README.md#version-française) |

## Compiler et tester

Compiler et flasher : [docs/installer.md](docs/installer.md#version-française). Sur le PC de l'auteur, `.\tools\idf.ps1` enveloppe `idf.py` (PowerShell, jamais Git Bash).

Le noyau se teste sur un PC, sans carte ([docs/outils.md](docs/outils.md)) :

```shell
python test/host/lancer.py          # doit afficher le mode « complet (compilé + exécuté) »
python web/tests/parcours.py        # la page de réglages, contre un faux appareil
```

Une compilation réussie ou un test vert ne prouve pas que l'écran montre la bonne chose : seule la carte le prouve.

## Licence et crédits

- Code : [licence MIT](LICENSE). Composants tiers et leurs licences : [THIRD_PARTY.md](THIRD_PARTY.md).
- **Données météo par [Open-Meteo.com](https://open-meteo.com/)**, sous licence [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). L'API gratuite d'Open-Meteo est réservée à un usage non commercial ([ADR-0003](docs/decisions/0003-reglages-par-page-web-et-meteo-open-meteo.md)). Avec la source « Automatique » (le défaut), la météo vient de **Vigie**, le service de l'auteur, qui relaie Météo-France (Licence Ouverte 2.0) en France et outre-mer et Open-Meteo ailleurs ; le crédit nomme ce service, « via Vigie », et Open-Meteo répond directement quand Vigie ne répond pas ([ADR-0031](docs/decisions/0031-vigie-source-meteo-de-l-ecran.md)). Quand vous les choisissez comme source, l'appareil lit lui-même **MET Norway** (api.met.no ; CC BY 4.0 et NLOD 2.0, données adaptées) ou le **NWS** (api.weather.gov ; données ouvertes, ni approuvé ni parrainé par le NWS) et montre la mention du service qui a réellement donné la météo ([ADR-0014](docs/decisions/0014-met-norway-et-nws-comme-sources.md), [THIRD_PARTY.md](THIRD_PARTY.md)).
- **Ce qui sort de l'appareil, et les conditions qui s'appliquent.** Pour afficher la météo, l'appareil appelle Vigie (source « Automatique », plus bas), Open-Meteo, MET Norway ou le NWS en HTTPS : chacun de ces services voit l'adresse IP de votre connexion et une position arrondie du lieu choisi, jamais la position exacte : deux décimales (environ 1 km) pour Open-Meteo, MET Norway et le NWS, le nœud de la grille de prévision de 0,05 ° de Vigie (environ 5 km) pour Vigie ([ADR-0047](docs/decisions/0047-la-position-envoyee-est-le-noeud.md)) ; la position exacte reste dans l'appareil, et le journal série n'écrit aucune coordonnée. Deux autres services voient cette adresse IP. **Vigie** (`vigie.auxfilsdesidees.fr`, le service de l'auteur) reçoit ce nœud et la langue de l'écran toutes les 15 minutes par défaut, et ce nœud une fois par jour pour les normales climatiques, parce que les alertes officielles sont **actives par défaut** (les couper, ou donner une autre adresse, dans les réglages : [api-reglages.md §14](docs/api-reglages.md#14-alertes-officielles-vigie)) ; avec la source météo « Automatique » (le défaut), il reçoit aussi cette position toutes les 10 minutes pour la météo, alertes actives ou non (choisir une autre source météo pour l'éviter, [ADR-0031](docs/decisions/0031-vigie-source-meteo-de-l-ecran.md)) ; dès qu'un spot de mer est choisi, il reçoit aussi l'identifiant du spot et votre plage de vent (§15), et l'appareil télécharge sa liste de spots quand vous ouvrez « Ajouter un spot » sur l'écran. **Le service de géocodage d'Open-Meteo** (`geocoding-api.open-meteo.com`) reçoit le texte tapé dans la recherche de ville, avec la langue de l'écran. Les conditions d'utilisation de MET Norway laissent la confidentialité des données personnelles des utilisateurs au développeur de l'application, et demandent qu'un humain responsable les lise et les accepte avant d'utiliser le service (<https://api.met.no/doc/TermsOfService>, lues le 08/11/2026) : **qui compile et fait tourner ce firmware les accepte pour ses propres appareils**. Le `User-Agent` envoyé à MET Norway et au NWS nomme ce dépôt (`github.com/Axellum/meridien`) comme contact ; si vous redistribuez un binaire ou faites tourner beaucoup d'appareils, mettez-y votre propre contact (`USER_AGENT` dans `components/core/include/ecran/meteo_requete_fournisseurs.hpp`).
