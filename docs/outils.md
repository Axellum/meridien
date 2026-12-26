# Development tools

## English · [Français](#version-française)

---

What is useful today to check a change on a PC, without a board. This page was shortened on 22/12/2026: the old text, with its dated measurements and stories, is in the git history (`git show 1e06ccf:docs/outils.md`).

No test on the PC replaces a trial on the board.

### What is installed

The author works on Windows, with these tools **outside the repository** and without changing the system PATH.

| Tool | Version | Used for |
|---|---|---|
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261104): `clang++`, `clang-format`, `clang-tidy` | clang 23.1.5 | compiling **and running** the core tests, with error detectors (AddressSanitizer for memory, UBSan for undefined behaviour); rendering the screens; C/C++ formatting |
| [`gitleaks`](https://github.com/gitleaks/gitleaks) | 8.30.1 | looking for secrets before a commit and in the history |
| `ruff` (pip) | 0.16.10 in the CI | checking the Python files |
| Python, Node, `playwright` and its Chromium | Python 3.13 in the CI | scripts, fake device, run-through of the settings page |
| Pillow, fontTools, `tzdata` (pip) | pinned in `.github/exigences/controles.txt` | icons, sheets of renders, fonts, time zones of the independent checks |
| `esptool`, `pyserial` (pip) | — | writing to the board, serial log |

### Using the tools

`<tools>` is the folder that holds `env_hote.ps1`, `llvm-mingw\` and `gitleaks\`. It is different on every PC and never written in the repository. `tools\trouver_outils.ps1` looks for it; the first of these that contains `env_hote.ps1` wins:

1. the environment variable `MERIDIEN_OUTILS`;
2. `$Outils` in `tools\local.ps1` (ignored by git; model: `tools\local.example.ps1`), of the working folder, or else of the main folder of the repository;
3. a folder named `_outils` in a parent folder of the repository.

If nothing is found, the scripts stop with exit code 2 and say so. `env_hote.ps1` is a small local script, not in the repository: it puts `llvm-mingw\bin` and the pip `Scripts` folder in the PATH and sets `CXX`, for the current PowerShell session only. With `-Sanitizers`, `CXX` is a `clang++` that adds `-fsanitize=address,undefined`; without it, plain `clang++`, faster.

The core tests can do without this folder: `lancer.py` takes the compiler of `--cxx`, then of `CXX`, then `g++`, `clang++` or `c++` from the PATH.

### Automatic checks

| When | Command | What it does |
|---|---|---|
| Before every commit | hook `.githooks/pre-commit` → `tools/verifier.ps1 -Rapide` | only the staged files: secrets, core tests, independent checks, ruff, C/C++ formatting. The C++ tests are skipped, and replaced by the Python cross-checks, when no test reads the staged files |
| When you want | `.\tools\verifier.ps1` | the same on the whole repository; `-Web` adds the run-through of the settings page |
| Before pushing a branch | `python test/host/lancer.py`, then `python test/host/lancer.py --mutations --seulement <test_a,test_b>` for the tests you touched | the result goes into the pull request |
| Before publishing | `python tools/controle_publication.py --historique` | looks for private data (MAC addresses, personal paths) in the files and in the history. It looks for the Wi-Fi password only when told where it is, with `--env <file> --variable MERIDIEN_WIFI_MOT_DE_PASSE`: [publication.md](publication.md) |

- The hook is enabled once per repository: `git config core.hooksPath .githooks`. **Never** use `--no-verify`: fix the cause.
- In a worktree that does not have `.githooks` yet, run `.\tools\verifier.ps1 -Rapide` by hand.
- Formatting is blocking. The rule is `.clang-format`; generated files are left alone (`.clang-format-ignore`). To fix a file: `clang-format -i --style=file <file>`.
- The weather table of `meteo_wmo.hpp` is read by the fake device: keep its `// clang-format off`.

**Independent checks**: `python test/host/controles_independants.py`. It recomputes in Python the expected values of the tests, and checks the icons, the fonts, the Markdown links (`tools/controle_liens.py`) and the trial script of the 7B against a simulated board. No network, no compiler. A check whose Python module is missing is reported `SAUTÉ`; with `--exiger-tout` (the CI), that is a failure.

### Core tests

```powershell
. .\tools\trouver_outils.ps1; . "$(Trouver-Outils)\env_hote.ps1" -Sanitizers
python test/host/lancer.py                        # everything
python test/host/lancer.py --jobs 4 --durees      # four files at a time, and the time of each
python test/host/lancer.py --seulement test_api,test_appairage
python test/host/lancer.py --mutations --seulement test_appairage
```

The second line of the output gives the **mode**:

| Mode | Meaning |
|---|---|
| `complet  (compilé + exécuté)` | the tests are evaluated by the compiler (`static_assert`), then run. **This is the one required** |
| `complet  (exécuté seulement, sans static_assert)` | with `--execution`: same code, same tests, only run. Much shorter with clang |
| `syntaxe` | no PC compiler found, only the one of ESP-IDF: **nothing was run** |

| Option | Effect |
|---|---|
| `--seulement a,b` | only the test files whose name contains one of these pieces |
| `--jobs N` | N files at a time, or N mutations at a time with `--mutations` (1 by default). Not more than 4: one g++ process has reached 3.2 GB, and the author's PC crashed with six compilations at once |
| `--durees` | times and longest files, on the error output |
| `--mutations` | breaks the code on purpose, piece by piece: each break must make the intended test fail. The test is run first (seconds); the compiler evaluates it (minutes) only when that run does not settle it. The mutations of the 7B board layer (`mutations_carte_7b.py`) are only compiled, one at a time |
| `--controles-seuls` | only the Python cross-checks between the core and `main/`, `web/`, `boards/`, `docs/` |
| `--concerne FILE` | reads a list of changed files (`-`: standard input) and answers whether a C++ test reads one of them; any doubt answers yes |

**Mutations: only those of the tests you touched.** The complete pass is never required: GitHub runs it on `main` every Monday at 2:23 a.m., Paris time ([`mutations.yml`](../.github/workflows/mutations.yml)), or by hand with `gh workflow run mutations.yml`. When it is not green it opens an issue, or adds to the one already open, and the next green pass closes it. A mutation reported `NON DÉTECTÉE` is either a missing test (add it) or a change with no effect (replace the mutation). GitHub turns a scheduled workflow off after 60 days without activity on the repository: turn it on again in the Actions tab. The mutations of `main/horloge.cpp`, outside the core, have their own command: `python test/host/mutations_horloge.py`.

### Settings page

```powershell
python web/tests/parcours.py
```

It starts the fake device (`web/faux-serveur/serveur.mjs`), replays the page in Chromium at phone size, writes its captures in `web/captures/` and returns 0 only if everything passes. It needs Internet: the search for a town and the weather really call Open-Meteo.

Against a real device, set `URL_APPAREIL` (the address shown on the screen) and `CODE_APPAIRAGE` (the code shown on the screen) first. Careful: it then really changes settings of the device, and the test of the pairing lock blocks pairing for 60 seconds. Details: [web/README.md](../web/README.md).

### Continuous integration (GitHub Actions)

[`.github/workflows/ci.yml`](../.github/workflows/ci.yml) is the reference; this table sums it up. Unless noted, a job runs on pull requests, on pushes to `main` and by hand; `noyau-clang` and `noyau-gpp` only when `changements` says yes.

| Job (stable name) | What it does | Required to merge |
|---|---|---|
| `changements` | asks `lancer.py --concerne` whether the pull request touches something the C++ tests read; push, manual run, `ci.yml` modified or any doubt: yes | no (feeds `tests-noyau`) |
| `noyau-clang` | `python test/host/lancer.py --execution --jobs 4` with clang++-18 (`-fsanitize=address,undefined`): tests run, not evaluated first by the compiler (`noyau-gpp` does that), four test files at a time; fails if the runner is not in "complet" mode or ran no test | no (reported by `tests-noyau`) |
| `noyau-gpp` | `python test/host/lancer.py --jobs 4` with g++-14, tests evaluated by the compiler then run (AddressSanitizer only: g++ 14.2 cannot evaluate the `static_assert` of the tests with UBSan) | no (reported by `tests-noyau`) |
| `tests-noyau` | the verdict of the three jobs above; always runs. When `changements` says no, it runs the Python cross-checks alone | **yes** |
| `ruff` | `ruff check` on every tracked `.py` | **yes** |
| `clang-format` | formatting of every tracked C/C++ file | **yes** |
| `gitleaks` | secrets, in the whole history | **yes** |
| `firmware-tab5` | compiles the Tab5 firmware with the official ESP-IDF 5.5.5 image, checks the stacks (`tools/pile_statique.py`, see [troubleshooting](depannage.md#every-start-up-ends-in-a-restart-one-second-in-stack-protection-fault-in-task-main)), the project name and an unchanged `dependencies.lock` | **yes** |
| `firmware-waveshare-7b` | the same with `-DBOARD=waveshare-7b`, plus the settings of the 7B in `sdkconfig` | no |
| `controles-independants` | `controles_independants.py --exiger-tout` | no |
| `parcours-web` | the run-through of the settings page; needs an outside service, so only on `main` or by hand | no |
| `firmware-7b` (separate file, `firmware-7b.yml`) | by hand, on the branch you choose: builds the 7B firmware, with or without the black box, and keeps for one day the archive of `tools/emballer.py` (images, flash command, licence texts) and the ELF. The repository is public, so anyone signed in to GitHub can download them; a firmware with a Wi-Fi network compiled in is refused. On a pull request that changes this file or the packaging, both variants are built and checked, but nothing is kept | no |

- **What a green CI does not prove**: the screen, the touch, the memory and the speed on the board. Nothing is flashed.
- Memory leaks are not covered either: the leak detector is off, as on the PC.
- Every action is pinned to a commit; the pip tools are pinned to the hash of their files (`.github/exigences/*.txt`). To change a version, regenerate the file with the command written in its header (it needs `uv`) and use the same version on the PC.

### Rendering the screen on the PC (no board)

`tools/rendre.ps1` compiles the real interface files (`main/ui_*.cpp`, unchanged) with the same LVGL and the same configuration as the firmware, and writes PNG images. No board, no serial port, no ESP-IDF build.

```powershell
.\tools\rendre.ps1 -Lister                                    # scenes, variants, languages, sizes
.\tools\rendre.ps1 -Scene principal -Taille 1024x600 -Sortie <folder>
.\tools\rendre.ps1 -Scene temoin -Langue fr,de,tr -Planche    # plus one sheet per language
.\tools\rendre.ps1 -Variante attente                          # one variant
.\tools\rendre.ps1 -Instant 2026-11-06T14:05:00Z              # another fixed time (UTC)
.\tools\rendre.ps1 -Nettoyer                                  # forget the build cache
```

- **Without `-Sortie`, the images go to `docs/captures/ecran/`, which git tracks.** Give another folder for a trial.
- The script refuses to start while another build is running (`-Forcer` overrides) and fails if nothing was rendered.
- A sheet (`-Planche`) needs Pillow; `-Colonnes` sets its number of columns.
- LVGL is taken from `managed_components/` (after `.\tools\idf.ps1 reconfigure`), or from the folder given in `MERIDIEN_LVGL`.

**The scenes** (`tools/rendu/scenes/scene_<name>.cpp`; the header of each file explains its variants):

| Scene | What it shows or checks |
|---|---|
| `principal`, `principal_themes`, `auto`, `alertes` | the home screen, its themes, its automatic mode, the official alerts |
| `fuseaux` | the home screen in other time zones and across a clock change |
| `vigie_point` | the home screen and its pages on real Vigie answers; also drags the friezes |
| `ciel72`, `jour`, `details`, `mer`, `sources` | the 72 hours, one day, details, sea and sources pages |
| `sous_nuage` | the signs drawn under the clouds |
| `reglages`, `installation` | the settings and the guided set-up |
| `roue`, `toucher_heures`, `ouvertures` | the press-and-hold wheel, a tap on the friezes, the opening of the pages |
| `parcours`, `hote_appareil` | gestures replayed on the settings, over a host in memory, then over the logic of the device |
| `bonjour`, `temoin` | the diagnostic screen; the characters of the seven languages |

Several scenes replay gestures with a virtual finger and fail when the screen does not do what is expected. Many use **invented** data: the header says so. **Always look at the images**: a test does not see a text that touches the edge of its frame.

**Adding a scene** = adding one file; `scene_temoin.cpp` is the shortest model. Comments at its top tell the script what to compile and render: `rendu-sources`, `rendu-langues`, `rendu-langues-defaut`, `rendu-tailles`, `rendu-sequence`.

An interface file must include no ESP-IDF header beyond the stand-ins of `tools/rendu/bouchons/`. If one is missing, add it there; do not change the interface for the bench.

**Two checks, theme and memory**: `python tools/rendu/verifier_bascule.py <folder>` (a live change of theme gives the same image as the screen built directly) and `python tools/rendu/endurance.py` (the memory LVGL holds for the home screen does not grow over three simulated days). `BANC_CHRONO=1` prints drawing times, useful only to compare two versions.

**What the render does not cover**: the colours of the real panel, tearing, brightness, a real finger, speed and memory. It is not a photo of the board, and it was never compared pixel by pixel with one. The translations it shows were written by an AI; only the French is reviewed.

### Icons and fonts

These files of `main/assets/` are generated; do not edit them by hand. Each script has `--verifier`, which the independent checks run.

| File | Command to rebuild it |
|---|---|
| weather icons `icones_meteo.bin` | `python tools/icones/generer_icones.py` (Pillow) |
| text font `roboto_700.ttf` | `python tools/icones/generer_police_texte.py --source <original font>` (fontTools) |
| wheel icons `mdi_roue.ttf` | `python tools/icones/generer_police_roue.py --source <materialdesignicons-webfont.ttf>` (fontTools) |

The original fonts are not in the repository (hash in `tools/icones/*.json`). To add an entry to the wheel: one line in `tools/icones/roue_glyphes.json`, regenerate, then add the entry in the code (`components/core/include/ecran/roue_entrees.hpp` and `main/ecran_principal.cpp`). A weather icon size that is not embedded is not drawn; the log says `ICONE_ABSENTE`.

### Serial commands and test builds

The normal firmware answers these words on the serial console: `memoire`, `blocs`, `piles` (memory and stacks), `frises` (cost of a movement of the friezes; test patterns for a few seconds), `glisse_a` / `glisse_b` (two ways of drawing a dragged frieze) and `redemarrer`.

These builds are for measuring, **never for daily use**; write the normal firmware back afterwards:

| Option of `.\tools\idf.ps1 … build` | Adds |
|---|---|
| `-DMERIDIEN_BANC_ESSAI=ON` | a watchdog trial (`tourner3`, `tourner0`) and the Wi-Fi bench (`wifi_…`, [measurements](mesures/wifi-retour-arriere.md)) |
| `-DMERIDIEN_BANC_TLS=ON` | the bench of the TLS calculations (`tls_liste`, `tls_stop`…) |
| `-DMERIDIEN_MIRE_GRIS=ON` | a grey test pattern to film the panel ([measurements](mesures/mire-gris.md)) |
| `-DBOARD=waveshare-7b -DMERIDIEN_BOITE_NOIRE=ON` | the black box of the white flash (`trou`, `tas_dalle`, `tas_autre`, `priorite`, [the trial, in French](mesures/flash-blanc-7b.md)); 7B only |
| `-DMERIDIEN_AUTOTEST_REGLAGES=ON` | a virtual finger on the settings of the board; it proves nothing about a real finger |

These options stay in the build folder: set them back to `OFF`, or delete `build`, before the normal build.

---

## Version Française

---

# Outils de développement

Ce qui sert aujourd'hui à vérifier un changement sur un PC, sans carte. Cette page a été raccourcie le 22/12/2026 : l'ancien texte, avec ses mesures datées et ses récits, est dans l'historique git (`git show 1e06ccf:docs/outils.md`).

Aucun test sur le PC ne remplace un essai sur la carte.

### Ce qui est installé

L'auteur travaille sous Windows, avec ces outils **hors du dépôt** et sans modifier le PATH du système.

| Outil | Version | Sert à |
|---|---|---|
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261104) : `clang++`, `clang-format`, `clang-tidy` | clang 23.1.5 | compiler **et exécuter** les tests du noyau, avec des détecteurs d'erreurs (AddressSanitizer pour la mémoire, UBSan pour les comportements indéfinis) ; rendre les écrans ; mettre en forme le C/C++ |
| [`gitleaks`](https://github.com/gitleaks/gitleaks) | 8.30.1 | chercher des secrets avant un commit et dans l'historique |
| `ruff` (pip) | 0.16.10 dans la CI | contrôler les fichiers Python |
| Python, Node, `playwright` et son Chromium | Python 3.13 dans la CI | scripts, faux appareil, parcours de la page de réglages |
| Pillow, fontTools, `tzdata` (pip) | épinglés dans `.github/exigences/controles.txt` | icônes, planches de rendus, polices, fuseaux des contrôles indépendants |
| `esptool`, `pyserial` (pip) | — | écrire sur la carte, journal série |

### Se servir des outils

`<outils>` est le dossier qui contient `env_hote.ps1`, `llvm-mingw\` et `gitleaks\`. Il change d'un PC à l'autre et n'est jamais écrit dans le dépôt. `tools\trouver_outils.ps1` le cherche ; le premier de ceux-ci qui contient `env_hote.ps1` gagne :

1. la variable d'environnement `MERIDIEN_OUTILS` ;
2. `$Outils` dans `tools\local.ps1` (ignoré par git ; modèle : `tools\local.example.ps1`), celui du dossier de travail, sinon celui du dossier principal du dépôt ;
3. un dossier nommé `_outils` dans un dossier parent du dépôt.

Si rien n'est trouvé, les scripts s'arrêtent avec le code 2 et le disent. `env_hote.ps1` est un petit script local, hors du dépôt : il met `llvm-mingw\bin` et le dossier `Scripts` de pip dans le PATH et pose `CXX`, pour la session PowerShell en cours seulement. Avec `-Sanitizers`, `CXX` est un `clang++` qui ajoute `-fsanitize=address,undefined` ; sans, `clang++` simple, plus rapide.

On peut se passer de ce dossier pour les tests du noyau : `lancer.py` prend le compilateur donné par `--cxx`, puis par `CXX`, puis `g++`, `clang++` ou `c++` dans le PATH.

### Contrôles automatiques

| Quand | Commande | Ce qu'elle fait |
|---|---|---|
| Avant chaque commit | crochet `.githooks/pre-commit` → `tools/verifier.ps1 -Rapide` | les fichiers indexés seulement : secrets, tests du noyau, contrôles indépendants, ruff, mise en forme C/C++. Les tests C++ sont sautés, et remplacés par les contrôles croisés Python, quand aucun test ne lit les fichiers indexés |
| Quand on veut | `.\tools\verifier.ps1` | pareil sur tout le dépôt ; `-Web` ajoute le parcours de la page de réglages |
| Avant de pousser une branche | `python test/host/lancer.py`, puis `python test/host/lancer.py --mutations --seulement <test_a,test_b>` pour les tests touchés | le résultat va dans la pull request |
| Avant de publier | `python tools/controle_publication.py --historique` | cherche des données privées (adresses MAC, chemins personnels) dans les fichiers et dans l'historique. Il ne cherche le mot de passe Wi-Fi que si on lui dit où il est, avec `--env <fichier> --variable MERIDIEN_WIFI_MOT_DE_PASSE` : [publication.md](publication.md#version-française) |

- Le crochet s'active une fois par dépôt : `git config core.hooksPath .githooks`. **Jamais** `--no-verify` : corriger la cause.
- Dans un worktree qui n'a pas encore `.githooks`, lancer `.\tools\verifier.ps1 -Rapide` à la main.
- La mise en forme est bloquante. La règle est `.clang-format` ; `.clang-format-ignore` laisse tranquilles les fichiers générés. Pour corriger un fichier : `clang-format -i --style=file <fichier>`.
- La table météo de `meteo_wmo.hpp` est lue par le faux appareil : garder son `// clang-format off`.

**Contrôles indépendants** : `python test/host/controles_independants.py`. Il recalcule en Python les valeurs attendues des tests, et contrôle les icônes, les polices, les liens Markdown (`tools/controle_liens.py`) et le script d'essai de la 7B face à une carte simulée. Ni réseau, ni compilateur. Un contrôle dont le module Python manque est dit `SAUTÉ` ; avec `--exiger-tout` (la CI), c'est un échec.

### Tests du noyau

```powershell
. .\tools\trouver_outils.ps1; . "$(Trouver-Outils)\env_hote.ps1" -Sanitizers
python test/host/lancer.py                        # tout
python test/host/lancer.py --jobs 4 --durees      # quatre fichiers à la fois, et le temps de chacun
python test/host/lancer.py --seulement test_api,test_appairage
python test/host/lancer.py --mutations --seulement test_appairage
```

La deuxième ligne de la sortie donne le **mode** :

| Mode | Sens |
|---|---|
| `complet  (compilé + exécuté)` | les tests sont évalués par le compilateur (`static_assert`), puis exécutés. **C'est celui qui est exigé** |
| `complet  (exécuté seulement, sans static_assert)` | avec `--execution` : même code, mêmes tests, seulement exécutés. Bien plus court avec clang |
| `syntaxe` | aucun compilateur pour PC trouvé, seulement celui d'ESP-IDF : **rien n'a été exécuté** |

| Option | Effet |
|---|---|
| `--seulement a,b` | seulement les fichiers de test dont le nom contient un de ces morceaux |
| `--jobs N` | N fichiers à la fois, ou N mutations à la fois avec `--mutations` (1 par défaut). Pas plus de 4 : un processus g++ a atteint 3,2 Go, et le PC de l'auteur a planté à six compilations en même temps |
| `--durees` | temps et fichiers les plus longs, sur la sortie d'erreur |
| `--mutations` | casse le code exprès, morceau par morceau : chaque casse doit faire échouer le test prévu. Le test est d'abord exécuté (quelques secondes) ; le compilateur ne l'évalue (des minutes) que si l'exécution ne tranche pas. Les mutations de la couche carte de la 7B (`mutations_carte_7b.py`) sont seulement compilées, une par une |
| `--controles-seuls` | seulement les contrôles croisés Python entre le noyau et `main/`, `web/`, `boards/`, `docs/` |
| `--concerne FICHIER` | lit une liste de fichiers modifiés (`-` : entrée standard) et répond si un test C++ lit l'un d'eux ; tout doute répond oui |

**Mutations : seulement celles des tests touchés.** Le passage complet n'est jamais exigé : GitHub le fait sur `main` chaque lundi à 2 h 23 du matin, heure de Paris ([`mutations.yml`](../.github/workflows/mutations.yml)), ou à la main par `gh workflow run mutations.yml`. S'il n'est pas vert, il ouvre une issue ou complète celle qui est ouverte, et le passage vert suivant la ferme. Une mutation `NON DÉTECTÉE` est soit un test qui manque (l'ajouter), soit un changement sans effet (remplacer la mutation). GitHub coupe un passage programmé après 60 jours sans activité sur le dépôt : le réactiver dans l'onglet Actions. Les mutations de `main/horloge.cpp`, hors du noyau, ont leur propre commande : `python test/host/mutations_horloge.py`.

### Page de réglages

```powershell
python web/tests/parcours.py
```

Il lance le faux appareil (`web/faux-serveur/serveur.mjs`), rejoue la page dans Chromium à la taille d'un téléphone, écrit ses captures dans `web/captures/` et ne rend 0 que si tout passe. Il lui faut Internet : la recherche de ville et la météo appellent vraiment Open-Meteo.

Contre un vrai appareil, définir d'abord `URL_APPAREIL` (l'adresse affichée à l'écran) et `CODE_APPAIRAGE` (le code affiché à l'écran). Attention : il change alors vraiment des réglages de l'appareil, et l'essai du verrou bloque l'appairage 60 secondes. Détail : [web/README.md](../web/README.md).

### Intégration continue (GitHub Actions)

[`.github/workflows/ci.yml`](../.github/workflows/ci.yml) fait foi ; ce tableau le résume. Sauf mention, un job tourne sur les pull requests, les push sur `main` et à la main ; `noyau-clang` et `noyau-gpp` seulement quand `changements` répond oui.

| Job (nom stable) | Ce qu'il fait | Exigé pour fusionner |
|---|---|---|
| `changements` | demande à `lancer.py --concerne` si la pull request touche quelque chose que lisent les tests C++ ; push, lancement manuel, `ci.yml` modifié ou doute : oui | non (alimente `tests-noyau`) |
| `noyau-clang` | `python test/host/lancer.py --execution --jobs 4` avec clang++-18 (`-fsanitize=address,undefined`) : les tests sont exécutés, sans être évalués avant par le compilateur (`noyau-gpp` le fait), quatre fichiers de test à la fois ; échoue si le lanceur n'est pas en mode « complet » ou n'a exécuté aucun test | non (rapporté par `tests-noyau`) |
| `noyau-gpp` | `python test/host/lancer.py --jobs 4` avec g++-14, tests évalués par le compilateur puis exécutés (AddressSanitizer seul : g++ 14.2 ne sait pas évaluer les `static_assert` des tests avec UBSan) | non (rapporté par `tests-noyau`) |
| `tests-noyau` | le verdict des trois jobs ci-dessus ; tourne toujours. Quand `changements` répond non, il lance seuls les contrôles croisés Python | **oui** |
| `ruff` | `ruff check` sur tous les `.py` suivis | **oui** |
| `clang-format` | mise en forme de tous les fichiers C/C++ suivis | **oui** |
| `gitleaks` | secrets, dans tout l'historique | **oui** |
| `firmware-tab5` | compile le firmware du Tab5 avec l'image officielle d'ESP-IDF 5.5.5, contrôle les piles (`tools/pile_statique.py`, voir le [dépannage](depannage.md#chaque-démarrage-finit-en-redémarrage-au-bout-dune-seconde--stack-protection-fault-dans-la-tâche-main)), le nom du projet et un `dependencies.lock` inchangé | **oui** |
| `firmware-waveshare-7b` | pareil avec `-DBOARD=waveshare-7b`, plus les réglages de la 7B dans `sdkconfig` | non |
| `controles-independants` | `controles_independants.py --exiger-tout` | non |
| `parcours-web` | le parcours de la page de réglages ; il dépend d'un service extérieur, donc seulement sur `main` ou à la main | non |
| `firmware-7b` (fichier à part, `firmware-7b.yml`) | à la main, sur la branche choisie : construit le firmware de la 7B, avec ou sans la boîte noire, et garde un jour l'archive de `tools/emballer.py` (images, commande de flash, textes des licences) et l'ELF. Le dépôt est public : toute personne connectée à GitHub peut les télécharger ; un firmware où un réseau Wi-Fi est compilé est refusé. Sur une pull request qui change ce fichier ou l'emballage, les deux variantes sont construites et contrôlées, mais rien n'est gardé | non |

- **Ce qu'une CI verte ne prouve pas** : l'écran, le tactile, la mémoire et la vitesse sur la carte. Rien n'est flashé.
- Non couvert : les fuites de mémoire (le détecteur de fuites est coupé, comme sur le PC).
- Chaque action est épinglée à un commit ; les outils pip le sont à l'empreinte de leurs fichiers (`.github/exigences/*.txt`). Pour changer une version, régénérer le fichier par la commande écrite dans son en-tête (elle demande `uv`) et mettre la même version sur le PC.

### Rendu de l'écran sur le PC (sans carte)

`tools/rendre.ps1` compile les vrais fichiers d'interface (`main/ui_*.cpp`, sans les modifier) avec le même LVGL et la même configuration que le firmware, et écrit des images PNG. Ni carte, ni port série, ni compilation ESP-IDF.

```powershell
.\tools\rendre.ps1 -Lister                                    # scènes, variantes, langues, tailles
.\tools\rendre.ps1 -Scene principal -Taille 1024x600 -Sortie <dossier>
.\tools\rendre.ps1 -Scene temoin -Langue fr,de,tr -Planche    # plus une planche par langue
.\tools\rendre.ps1 -Variante attente                          # une variante
.\tools\rendre.ps1 -Instant 2026-11-06T14:05:00Z              # une autre heure fixée (UTC)
.\tools\rendre.ps1 -Nettoyer                                  # oublier le cache de compilation
```

- **Sans `-Sortie`, les images vont dans `docs/captures/ecran/`, que git suit.** Donner un autre dossier pour un essai.
- Le script refuse de démarrer pendant une autre compilation (`-Forcer` passe outre) et échoue si rien n'a été rendu.
- Une planche (`-Planche`) demande Pillow ; `-Colonnes` fixe son nombre de colonnes.
- LVGL est pris dans `managed_components/` (après `.\tools\idf.ps1 reconfigure`), ou dans le dossier donné par `MERIDIEN_LVGL`.

**Les scènes** (`tools/rendu/scenes/scene_<nom>.cpp` ; l'en-tête de chaque fichier explique ses variantes) :

| Scène | Ce qu'elle montre ou vérifie |
|---|---|
| `principal`, `principal_themes`, `auto`, `alertes` | l'accueil, ses thèmes, son mode automatique, les alertes officielles |
| `fuseaux` | l'accueil dans d'autres fuseaux et à travers un changement d'heure |
| `vigie_point` | l'accueil et ses pages sur de vraies réponses de Vigie ; fait aussi glisser les frises |
| `ciel72`, `jour`, `details`, `mer`, `sources` | les pages 72 heures, un jour, détails, mer et sources |
| `sous_nuage` | les signes dessinés sous les nuages |
| `reglages`, `installation` | les réglages et l'installation guidée |
| `roue`, `toucher_heures`, `ouvertures` | la roue d'appui long, un toucher sur les frises, l'ouverture des pages |
| `parcours`, `hote_appareil` | des gestes rejoués sur les réglages, au-dessus d'un hôte en mémoire, puis de la logique de l'appareil |
| `bonjour`, `temoin` | l'écran de diagnostic ; les caractères des sept langues |

Plusieurs scènes rejouent des gestes avec un doigt virtuel et échouent quand l'écran ne fait pas ce qui est attendu. Beaucoup utilisent des données **inventées** : l'en-tête le dit. **Toujours regarder les images** : un test ne voit pas un texte qui touche le bord de son cadre.

**Ajouter une scène** = ajouter un fichier ; `scene_temoin.cpp` est le modèle le plus court. Des commentaires en tête disent au script quoi compiler et rendre : `rendu-sources`, `rendu-langues`, `rendu-langues-defaut`, `rendu-tailles`, `rendu-sequence`.

Un fichier d'interface ne doit inclure aucun en-tête ESP-IDF en dehors des remplaçants de `tools/rendu/bouchons/`. S'il en manque un, l'ajouter là ; ne pas modifier l'interface pour le banc.

**Deux contrôles, thème et mémoire** : `python tools/rendu/verifier_bascule.py <dossier>` (un changement de thème à chaud donne la même image que l'écran construit directement) et `python tools/rendu/endurance.py` (la mémoire que LVGL tient pour l'accueil ne grandit pas sur trois journées simulées). `BANC_CHRONO=1` écrit des temps de dessin, utiles seulement pour comparer deux versions.

**Ce que le rendu ne couvre pas** : les couleurs de la vraie dalle, la déchirure, la luminosité, un vrai doigt, la vitesse et la mémoire. Ce n'est pas une photo de la carte, et il n'a jamais été comparé à une carte pixel par pixel. Les traductions qu'il montre ont été écrites par une IA ; seul le français est relu.

### Icônes et polices

Ces fichiers de `main/assets/` sont générés ; ne pas les modifier à la main. Chaque script a un mode `--verifier`, que lancent les contrôles indépendants.

| Fichier | Commande pour le refaire |
|---|---|
| icônes météo `icones_meteo.bin` | `python tools/icones/generer_icones.py` (Pillow) |
| police des textes `roboto_700.ttf` | `python tools/icones/generer_police_texte.py --source <police d'origine>` (fontTools) |
| icônes de la roue `mdi_roue.ttf` | `python tools/icones/generer_police_roue.py --source <materialdesignicons-webfont.ttf>` (fontTools) |

Les polices d'origine ne sont pas dans le dépôt (empreinte dans `tools/icones/*.json`). Pour ajouter une entrée à la roue : une ligne dans `tools/icones/roue_glyphes.json`, régénérer, puis ajouter l'entrée dans le code (`components/core/include/ecran/roue_entrees.hpp` et `main/ecran_principal.cpp`). Une taille d'icône météo non embarquée n'est pas dessinée ; le journal dit `ICONE_ABSENTE`.

### Commandes série et binaires d'essai

Le firmware normal répond à ces mots sur la console série : `memoire`, `blocs`, `piles` (mémoire et piles), `frises` (coût d'un mouvement des frises ; motifs d'essai quelques secondes), `glisse_a` / `glisse_b` (deux façons de dessiner une frise qui glisse) et `redemarrer`.

Ces binaires servent à mesurer, **jamais à l'usage de tous les jours** ; remettre ensuite le firmware normal :

| Option de `.\tools\idf.ps1 … build` | Ajoute |
|---|---|
| `-DMERIDIEN_BANC_ESSAI=ON` | un essai du chien de garde (`tourner3`, `tourner0`) et le banc Wi-Fi (`wifi_…`, [mesures](mesures/wifi-retour-arriere.md)) |
| `-DMERIDIEN_BANC_TLS=ON` | le banc des calculs TLS (`tls_liste`, `tls_stop`…) |
| `-DMERIDIEN_MIRE_GRIS=ON` | une mire de gris pour filmer la dalle ([mesures](mesures/mire-gris.md)) |
| `-DBOARD=waveshare-7b -DMERIDIEN_BOITE_NOIRE=ON` | la boîte noire du flash blanc (`trou`, `tas_dalle`, `tas_autre`, `priorite`, [l'essai](mesures/flash-blanc-7b.md)) ; 7B seulement |
| `-DMERIDIEN_AUTOTEST_REGLAGES=ON` | un doigt virtuel sur les réglages de la carte ; il ne prouve rien sur un vrai doigt |

Ces options restent dans le dossier de compilation : les remettre à `OFF`, ou effacer `build`, avant la compilation normale.
