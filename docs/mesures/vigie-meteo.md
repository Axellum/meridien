# Météo de Vigie (`GET /v1/point`) : taille des réponses, lecture sur le PC, mémoire et binaire

> **Summary (EN)** — Measured on 2026-12-09 on the PC only ([ADR-0031](../decisions/0031-vigie-source-meteo-de-l-ecran.md)).
> Five real answers of the public Vigie instance weigh 30,843 to 62,821 bytes of JSON and **5,500 to 11,350 bytes on the wire**
> (gzip), 0.23 to 0.67 s round trip from the PC. The pure reader (`vigie_point.hpp`, same code as the device) reads one in
> **0.50 to 0.67 ms at best, 0.56 to 0.78 ms median** on the PC (clang -O2, PC busy with other compilations). Firmware: the binary
> grows by **+37,312 bytes (Tab5) and +37,392 bytes (Waveshare 7B)**, static internal RAM by **+128 bytes** (`.bss`) on both;
> everything else is in PSRAM (11.7 kB for the reader, allocated once; 2 × 7.8 kB for the forecasts; 2 × 160 kB during a request).
> **Not seen on a board**: the parse time on the ESP32-P4, free internal RAM and stack at run time, a real fallback, the screen.

**Vu sur** : le PC seulement (Windows 11, Ryzen 9800X3D ; clang 23.1.5 llvm-mingw ; ESP-IDF 5.5.5), aucune carte, 09/12/2026.
Branche `claude/donnees-vigie-33ddd4` ; « avant » = sa base `f06a1e9` (le contrat des prévisions riches, sans Vigie). Rien n'a été
flashé : ni durée sur la carte, ni RAM interne libre à l'exécution, ni écran. Ce qui n'a pas été vu est écrit **non vérifié**.

## 1. La réponse

Cinq lieux demandés le 09/12/2026 entre 08:57:25 et 08:57:58 UTC sur l'instance publique, avec `Accept-Encoding: gzip`, comme le fait
l'appareil (`test/host/capturer_vigie_point.py` ; fichiers et provenance : [LISEZMOI_vigie_point.md](../../test/host/donnees/LISEZMOI_vigie_point.md)).

| Lieu | Service relayé | JSON (octets) | Sur le fil, gzip (octets) | Aller-retour depuis le PC | Heures | Jours | Série de 14 j (pluie / ciel) | Pluie proche |
|---|---|---:|---:|---:|---:|---:|---|---|
| Lorient | Météo-France (AROME, ARPEGE) | 62 821 | 10 612 | 312 ms | 72 | 14 | 336 / 336 | 12 pas de 5 min (PIAF) |
| Strasbourg | Météo-France (AROME, ARPEGE) | 62 694 | 11 350 | 361 ms | 72 | 14 | 336 / 336 | 12 pas de 5 min (PIAF), pluie à la capture |
| Oslo | Open-Meteo | 49 532 | 8 495 | 667 ms | 72 | 14 | 336 / 336 | 4 quarts d'heure du modèle |
| Adélaïde | Open-Meteo | 47 000 | 7 663 | 228 ms | 72 | 14 | 335 / 335 | 4 quarts d'heure du modèle |
| Fort-de-France | Météo-France (AROME Outre-mer) | 30 843 | 5 500 | 225 ms | 35 | 14 | 35 / 0 | 6 pas de 5 min (radar prolongé par Vigie) |

En-têtes de toutes les réponses : `Content-Encoding: gzip`, `Cache-Control: public, max-age=450, s-maxage=900`. La borne de l'appareil
est de 160 Ko (`vigie_point::TAILLE_REPONSE_MAX`), 2,5 fois la plus grande réponse ; une réponse plus grande est refusée entière et
Open-Meteo répond.

**Conventions relevées sur ces réponses** (recoupées par le contrôle Python indépendant) : les cumuls de `hourly` (pluie, probabilité,
UV) et `rain_hourly` portent sur l'heure qui **précède** leur étiquette, comme chez Open-Meteo, alors que le schéma de Vigie écrit
« start of the hour » ; `sky_hourly` est déjà recalé ; `rain_nowcast.start_utc` est le début du premier pas. Le lecteur recale donc les
cumuls d'une heure, sauf quand Vigie relaie son secours MET Norway (`next_1_hours` : l'heure qui commence à l'étiquette, lu dans le
code de vigie_api ; aucune vraie réponse de ce secours capturée). L'application Android de Vigie ne les recale pas (lu dans son code,
non vérifié sur un téléphone). Recalage provisoire : Vigie datera ses heures par leur début (décision d'Axel du 09/12/2026) ; il
disparaîtra alors, et ces captures seront à refaire ([ADR-0031](../decisions/0031-vigie-source-meteo-de-l-ecran.md)).

## 2. Lecture sur le PC

Méthode : un petit banc hors dépôt appelle `vigie_point::analyser_point` (le même en-tête que le firmware) sur chaque réponse, une fois
pour chauffer puis 300 fois, `std::chrono::steady_clock`, clang 23.1.5 `-O2`. Le PC faisait tourner en même temps deux campagnes de
mutations et une compilation du firmware : chiffres hauts, à prendre comme un ordre de grandeur.

| Lieu | Minimum | Médiane | 95 % sous |
|---|---:|---:|---:|
| Lorient | 655 µs | 755 µs | 3 358 µs |
| Strasbourg | 666 µs | 777 µs | 5 455 µs |
| Oslo | 633 µs | 772 µs | 7 016 µs |
| Adélaïde | 601 µs | 723 µs | 5 026 µs |
| Fort-de-France | 497 µs | 559 µs | 2 437 µs |

Sur l'ESP32-P4 : **non mesuré**. L'appareil journalise la durée de chaque analyse (« Vigie : … analysés en … µs ») : à relever au premier
essai sur une carte.

## 3. Mémoire et binaire

`idf.py size` des deux compilations de chaque carte (`-B build\<nom>`, `sdkconfig` à part, `CMAKE_BUILD_PARALLEL_LEVEL=4`), aucun
avertissement dans les journaux. La page de réglages est embarquée (gzip) : elle a encore changé de deux lignes après ces mesures
(Météo-France reconnu par le lien du crédit plutôt que par son nom) : environ 140 octets de texte avant compression, non remesurés.

| Mesure | Tab5 avant | Tab5 après | Écart | 7B avant | 7B après | Écart |
|---|---:|---:|---:|---:|---:|---:|
| `meridien.bin` (octets) | 2 637 584 | 2 674 896 | +37 312 | 2 620 736 | 2 658 128 | +37 392 |
| RAM interne statique (DIRAM utilisée) | 136 938 | 137 066 | +128 | 147 322 | 147 450 | +128 |
| dont `.bss` | 31 792 | 31 920 | +128 | 31 624 | 31 752 | +128 |
| Code en flash (Tab5, `.text`) | 1 484 188 | 1 516 762 | +32 574 | — | — | — |
| Constantes en flash (Tab5, `.rodata`) | 1 047 448 | 1 052 184 | +4 736 | — | — | — |

Sur la 7B, code et constantes sont en PSRAM ([ADR-0028](../decisions/0028-7b-code-en-psram-et-cache-l2-256-ko.md)) : l'écart du binaire
est du même ordre. Les +128 octets de RAM interne : le nom du service relayé gardé avec la météo (48 octets) et la copie qu'en lit
l'écran (48 octets), quelques pointeurs et compteurs.

**PSRAM, allouée à la première utilisation et jamais rendue** (tailles des structures compilées en 32 bits sur le PC) :

| Quoi | Octets | Où |
|---|---:|---|
| Lecture de Vigie : mémoire de l'analyse (3 728) + prévisions lues (7 800) + diagnostics (120) | ≈ 11 660 | `meteo_client.cpp`, première requête à Vigie |
| Prévisions publiées avec la météo | 7 800 | `meteo_etat.cpp`, première publication |
| Copie lue par l'écran principal | 7 800 | `ecran_principal.cpp`, premier rafraîchissement |

**Pendant une requête seulement** : deux tampons de 160 Ko en PSRAM (réponse reçue et texte décompressé, `http_commun.h`), rendus après
chaque essai ; Open-Meteo en prend deux de 64 Ko.

**RAM interne libre et pile à l'exécution : non mesurées** (aucune carte). La tâche des données journalise sa marge de pile après chaque
requête (`tache_donnees_journaliser_pile`) ; la requête à Vigie garde sur la pile l'adresse (81 octets), l'URL (129 octets) et le contexte de
lecture pendant la prise de contact TLS.

## 4. Rythme

Une requête toutes les 10 minutes plus au plus 1 minute d'aléa, soit environ 140 requêtes par jour et par écran ; après un échec 5, 10,
20 puis 30 minutes, 30 au moins après un HTTP 429 ou 503, Open-Meteo répondant pendant ce temps (`vigie_point_requete.hpp`, testé sur
le PC). Aucune requête réelle de l'appareil n'a été observée.

## Non vérifié

Tout ce qui demande une carte : durée d'analyse sur le P4, RAM interne libre et marge de pile, la première image avec les prévisions de
Vigie (l'accueil qui les dessine est un autre lot), un repli réel sur Open-Meteo, une pause après un 429, le crédit « via Vigie » à
l'écran.
