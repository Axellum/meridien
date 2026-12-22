# AGENTS.md — consignes pour les agents IA (Claude, Codex, Cursor, Gemini…)

Point d'entrée de tout agent qui travaille sur ce dépôt. Court exprès ; quand il diverge du code, le code gagne : corriger ce fichier.

## Ce qu'est le projet

Firmware natif ESP-IDF + LVGL 9 pour ESP32-P4 : écran météo, heure/date, réglages à l'écran et par une page web. **Autonome : ni Home Assistant, ni ESPHome.** Tourne tous les jours sur la Waveshare 7B ; compilé aussi pour le M5Stack Tab5. Depuis décembre 2026 : **corrections seulement**, ni nouvelle page ni nouvelle source. Lire [README.md](README.md), puis [docs/plan.md](docs/plan.md).

## À lire avant de toucher au code

1. [docs/plan.md](docs/plan.md) — priorités, critères de « fait », ce qui attend.
2. [docs/decisions/](docs/decisions/) — pourquoi les choix non évidents ont été faits (avant de « corriger » quelque chose qui a l'air faux).
3. [docs/recherche/](docs/recherche/) — faits sourcés et leurs « non vérifié ». Un fait « non vérifié » reste à vérifier avant de s'y appuyer.
4. [docs/recherche/04-audit-depot-tab5.md](docs/recherche/04-audit-depot-tab5.md) — broches, puces et pièges payés sur le firmware ESPHome (écran noir au boot, bus I2S, reset C6…).
5. [CONTRIBUTING.md](CONTRIBUTING.md) — proposer un changement : tests, crochet de commit, journal des changements, ce qui ne va pas dans le dépôt.

## Compiler

PowerShell, jamais Git Bash. `.\tools\idf.ps1 build` utilise l'ESP-IDF 5.5.5 dont le dossier est donné dans `tools/local.ps1` (copie de `tools/local.example.ps1`, non suivie par git) ; chez Axel c'est l'installation d'ESPHome : ne jamais la modifier. `CMAKE_BUILD_PARALLEL_LEVEL=4` (le PC a planté à 6). Une seule compilation à la fois sur le PC : vérifier qu'aucune autre session ne compile (`ninja`, `esphome`). Un `.\tools\idf.ps1 build` qui réussit ne prouve pas que ça marche : voir « Fait ».

**Tests du noyau sur le PC** : `. <dossier des outils hôte>\env_hote.ps1 -Sanitizers` puis `python test/host/lancer.py` (mutations d'un sujet : `--mutations --seulement <test_a,test_b>`). Le lanceur doit afficher le mode « complet (compilé + exécuté) » ; en mode « syntaxe » rien n'a été exécuté. Outils installés, emplacement, ce qui manque : [docs/outils.md](docs/outils.md).

**Avant chaque commit, un crochet** (`.githooks/pre-commit` → `tools/verifier.ps1 -Rapide`) refuse un secret, un test du noyau qui échoue, une erreur ruff ou un écart de mise en forme C/C++. **Jamais `--no-verify`** : corriger la cause. Dans un worktree qui n'a pas encore `.githooks`, lancer `.\tools\verifier.ps1 -Rapide` à la main avant de commiter. Mise en forme C/C++ : `.clang-format` (clang-format 23.1.5) fait foi et le contrôle est bloquant ; corriger avec `clang-format -i --style=file <fichier>`. La CI (`.github/workflows/ci.yml`) rejoue ces contrôles sous Linux et compile le Tab5 : [docs/outils.md](docs/outils.md).

## Règles de code

1. **Noyau pur** (`components/core/`) : C++ sans include ESP-IDF, testable sur PC. Pilotes, interface et carte sont derrière des interfaces.
2. **Une carte = un dossier** `boards/<carte>/` (broches, pilotes, `sdkconfig.defaults.board`). Aucun `if (tab5)` dans le code applicatif.
3. Erreurs : `esp_err_t` aux frontières, pas d'exceptions C++ (désactivées par défaut dans ESP-IDF).
4. Aucun secret dans le dépôt, les journaux, les exports ni la page web (clés masquées). Les réglages et clés vivent en NVS.
5. Aucune couleur écrite en dur : rôles de palette. Textes d'écran en français via une table de traduction ; accents et « ° » toujours ; une icône MDI n'est jamais un rectangle vide.
6. Pas de domotique, pas d'identifiant d'entité Home Assistant, pas de dépendance à ESPHome.
7. `esp_hosted` / `esp_wifi_remote` : **épingler** à la version qui marche avec le C6 actuel. Ne jamais proposer la mise à jour du C6 (décision d'Axel du 16/10/2026 : « j'ai peur de bloquer l'écran »).
8. Pas de numéro de version dans les noms de modules ou de dossiers : les versions sont des tags git.

## Matériel : limites strictes

- **Flasher une carte seulement sur demande explicite d'Axel.** Les deux Tab5 et la 7B sont à lui ; au moins deux sont en service chez lui. Avant le premier flash d'une carte : sauvegarde complète de la flash (`esptool read-flash`, `--no-stub`, vérifier le fichier relu), vérification de la MAC.
- Verrou de l'appareil et ports série : propres au PC d'Axel (script `verrous.py` hors dépôt). Le numéro de port change avec la prise USB : retrouver la carte par sa MAC, lue sur la puce (jamais écrite dans le dépôt), et la relire avant d'écrire.
- Ouvrir ou fermer le port série USB peut réinitialiser la puce.
- Terminer chaque redémarrage logiciel par `esp_rom_software_reset_system()` (sur P4 `esp_restart()` ne remet à zéro que les cœurs ; boucle du lien C6 sur la 7B).
- Deux révisions d'écran Tab5 (ST7123, ST7121) plus l'ILI9881C d'origine : détecter le contrôleur avant d'initialiser le DSI.

## Préférences du produit (le goût de l'auteur, jugé sur l'écran réel)

Transitions instantanées, sans fondu. Popups au pixel. Phrases courtes à l'écran et à la voix, jamais un code ni un état brut. L'écran revient tout seul après une mise à jour ou un redémarrage. Une réutilisation plutôt que N copies. Plus joli d'abord, mesurer avant de sacrifier l'un à l'autre.

## Fait

**Un changement est « fait » seulement quand l'effet demandé a été constaté** : écran, journal série, version et heure de compilation lues sur l'appareil, redémarrage compris. « Build OK », « flash OK » ou un test vert ne suffisent pas ; sinon écrire « non vérifié ».

## Documentation tenue avec le code

- Un résultat constaté (mesure, essai, incident) porte une ligne **« Vu sur »** : carte, révision d'écran, commit, date (jamais la MAC : le dépôt est public). Sans elle il n'est pas utilisable. Une carte reste « prévue » tant qu'aucun essai physique n'a eu lieu (la 7B a le sien depuis le 07/11/2026 : [docs/compatibilite.md](docs/compatibilite.md#version-française)).
- Tout incident diagnostiqué va dans [docs/depannage.md](docs/depannage.md) (symptôme → cause → solution, preuve, statut) **dans le même commit ou la même session** que le correctif.
- Le tableau de [docs/compatibilite.md](docs/compatibilite.md) change quand un état change ; une page par jalon dans `docs/mesures/`.

## Git

Dépôt GitHub **public** `Axellum/meridien` depuis le 08/11/2026 (remote `origin`) ; `main` est protégé (contrôles requis, ni force-push ni suppression ; on n'y pousse jamais directement). Tout ce qui est poussé est lisible par tous : `python tools/controle_publication.py --historique` avant, et aucun changement de visibilité sans le go explicite d'Axel ([docs/publication.md](docs/publication.md)).

Circuit d'un changement : une branche (`claude/<sujet>` pour un agent) ; `origin/main` fusionné dedans ; **avant de pousser**, `python test/host/lancer.py` en entier, en mode « complet (compilé + exécuté) », et les mutations des seuls tests touchés (`python test/host/lancer.py --mutations --seulement <test_a,test_b>`, résultat dans la description de la PR). La campagne complète des mutations (`.\tools\verifier.ps1 -Mutations`, plusieurs heures) reste possible à la main, elle n'est jamais exigée. Puis la branche est poussée, une PR est ouverte vers `main`, et elle est fusionnée par **merge commit** (`gh pr merge <n> --merge --match-head-commit <sha>`) quand les contrôles requis par la protection de `main` sont verts ; liste et rôle des jobs : [docs/outils.md](docs/outils.md#continuous-integration-github-actions). Stager fichier par fichier. Un commit = un sujet. Messages multilignes : `git commit -F <fichier>`. Nouvelle décision d'architecture : un ADR dans `docs/decisions/` (numéro suivant).

**Chaque commit qui touche une carte ou le firmware se termine par deux lignes** : `Carte:` (`tab5-st7121`, `tab5-st7123`, `tab5-ili9881c`, `waveshare-7b` ou `aucune`) et `Teste-sur:` (par exemple `tab5-st7121 le 2026-11-06`, ou `non testé sur carte`). Un jalon de phase = un tag annoté `jalon-<phase>-<carte>` qui liste le constaté et le non-constaté. Jamais « testé » dans un message sans carte, commit et date.
