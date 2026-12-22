# Compatibility

## English · [Français](#version-française)

---

As of 22/12/2026. **A function is “observed” only on the board where it was seen, with a commit and a date.** The long table of November 2026, test by test, is in the git history (`git show 1e06ccf:docs/compatibilite.md`) and in [`mesures/`](mesures/).

### Boards

| Board | State |
|---|---|
| **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (EK79007, GT911, 1024 × 600) | **the author's everyday screen** since 07/11/2026; runs `main` `1e06ccf` |
| **M5Stack Tab5, ST7121 display** (1280 × 720) | ran Meridien from 06 to 12/11/2026, then went back to its ESPHome firmware. The current version is compiled for it, **never started on it** |
| M5Stack Tab5, ST7123 display | detected in the code, **no picture**: its driver is not written |
| M5Stack Tab5, ILI9881C display (the first ones) | same |
| Other ESP32-P4 boards | not supported; see [starting from Meridien](reprendre-le-projet.md) |

### What was seen, and where

| Function | Waveshare 7B | Tab5 ST7121 |
|---|---|---|
| Picture and touch | Observed, judged on the panel by the author: `78417cb` (14/12), `b165312` (20/12), `a5a6b26` (22/12) | Observed in November (`e7a4803`) |
| Wi-Fi through the C6, time from the network | Observed (serial log, `1e06ccf`, 22/12) | Observed in November (`2a05811`) |
| Weather from Vigie, home page, friezes, rain slice by slice | Observed (`a5a6b26`, 22/12) | Not started |
| Official warnings, sea page | Requests answered (serial log); the pages have not been judged by the author | Not started |
| Settings page from a phone | Served (`1e06ccf`, 22/12); pairing with the code as it is now: not seen | Not seen |
| **First installation on a board with no Wi-Fi built in** | **Not seen** | **Not seen** |
| Change of Wi-Fi network with automatic roll-back | Not tried | Observed (`a244af0`, 07/11) |
| Sound | Not tried | Speaker and microphones observed (`5f797e3`, 07/11); nothing uses them |
| Voice assistant, calendar, update over the network | Not available (only the tested logic of the assistant exists) | Same |

Known problem: a [brief white flash](mesures/flash-blanc-7b.md) on the 7B.

### Firmware and board version: how it is noted

- A firmware is identified by its **git commit** (`git describe`) and its **board**. A firmware built from a modified tree (`-dirty`) proves nothing.
- A result carries a **“Seen on”** line: board, display, commit, date. No MAC address is published.
- A commit that touches a board or the firmware ends with `Carte:` and `Teste-sur:` ([AGENTS.md](../AGENTS.md)).

---

## Version Française

---

Au 22/12/2026. **Une fonction n'est « constatée » que sur la carte où on l'a vue, avec un commit et une date.** Le long tableau de novembre 2026, essai par essai, est dans l'historique git (`git show 1e06ccf:docs/compatibilite.md`) et dans [`mesures/`](mesures/).

### Les cartes

| Carte | État |
|---|---|
| **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (EK79007, GT911, 1024 × 600) | **l'écran de tous les jours de l'auteur** depuis le 07/11/2026 ; tourne `main` `1e06ccf` |
| **M5Stack Tab5, écran ST7121** (1280 × 720) | a fait tourner Méridien du 06 au 12/11/2026, puis est revenu à son firmware ESPHome. La version actuelle est compilée pour lui, **jamais démarrée dessus** |
| M5Stack Tab5, écran ST7123 | détecté par le code, **pas d'image** : son pilote n'est pas écrit |
| M5Stack Tab5, écran ILI9881C (les premiers) | pareil |
| Autres cartes ESP32-P4 | non gérées ; voir [partir de Meridien](reprendre-le-projet.md#version-française) |

### Ce qui a été vu, et où

| Fonction | Waveshare 7B | Tab5 ST7121 |
|---|---|---|
| Image et tactile | Constaté, jugé sur la dalle par l'auteur : `78417cb` (14/12), `b165312` (20/12), `a5a6b26` (22/12) | Constaté en novembre (`e7a4803`) |
| Wi-Fi par le C6, heure du réseau | Constaté (journal série, `1e06ccf`, 22/12) | Constaté en novembre (`2a05811`) |
| Météo de Vigie, accueil, frises, pluie tranche par tranche | Constaté (`a5a6b26`, 22/12) | Pas démarré |
| Vigilances officielles, page mer | Requêtes servies (journal série) ; pages pas jugées par l'auteur | Pas démarré |
| Page de réglages depuis un téléphone | Servie (`1e06ccf`, 22/12) ; appairage avec le code tel qu'il est : non vu | Non vu |
| **Première installation sur une carte sans Wi-Fi compilé** | **Non vu** | **Non vu** |
| Changement de réseau Wi-Fi avec retour arrière | Pas essayé | Constaté (`a244af0`, 07/11) |
| Son | Pas essayé | Haut-parleur et micros constatés (`5f797e3`, 07/11) ; rien ne s'en sert |
| Assistant vocal, calendrier, mise à jour par le réseau | Absent (seule la logique de l'assistant existe, testée sur PC) | Idem |

Défaut connu : un [bref flash blanc](mesures/flash-blanc-7b.md) sur la 7B.

### Version du firmware et de la carte : comment on la note

- Un firmware est identifié par son **commit git** (`git describe`) et sa **carte**. Un firmware compilé depuis un dépôt modifié (`-dirty`) ne prouve rien.
- Un résultat porte une ligne **« Vu sur »** : carte, écran, commit, date. Aucune adresse MAC n'est publiée.
- Un commit qui touche une carte ou le firmware se termine par `Carte:` et `Teste-sur:` ([AGENTS.md](../AGENTS.md)).
