# ADR-0051 — La trace d'un plantage : quelques adresses gardées au redémarrage, pas d'image de la mémoire

> **English summary.** When the firmware crashes, the board restarts by itself and the description of the crash only goes to the
> serial port, where nobody is listening. The screen now keeps a 268-byte trace: kind of crash, task, registers, the start of the ELF's
> SHA-256, uptime, the text of an `abort` or `assert`, and up to 24 **code addresses** found on the stack. It is written during the
> crash into the RTC memory (which the restart does not clear), moved to NVS at the next start-up, and read in the serial log, with the
> `plantage` serial command, or in `GET /api/system`. A full ESP-IDF core dump was rejected: it needs a new partition, which an
> over-the-air update cannot add, on an area of the 7B's flash that we promised not to touch, and it would copy to flash the stacks,
> where a password can lie. Status: **proposed**; seen on host tests and in a build for the 7B, **no crash seen on a board yet**.

- **Statut** : **proposée**, écrite le 23/12/2026 (chantier de stabilité). Vue sur les tests du noyau et une compilation pour la 7B ;
  **aucun plantage provoqué sur une carte**, donc la capture elle-même est non vérifiée.
- **Contexte** : quand le firmware plante, ESP-IDF écrit les registres et la pile sur le port série, puis redémarre. L'écran posé dans
  la maison n'a personne au bout du câble : il ne restait que « cause du redémarrage : plantage (exception) ». L'ELF de chaque version
  installée est gardé, mais sans adresse il ne sert à rien.
- **Décision** :
  1. **Quoi** : une structure de taille fixe, `ecran/trace_plantage.hpp` : genre (exception, `abort`, chien de garde des interruptions), tâche, cœur,
     registres utiles (`mepc`, `ra`, `sp`, `mcause`, `mtval`), durée depuis le démarrage, numéro du démarrage, nombre de plantages,
     début du SHA-256 de l'ELF, texte d'un `abort` ou d'un `assert`, et au plus 24 adresses prises sur la pile.
  2. **De la pile, seulement les adresses de code (firmware et ROM)**, et `mepc` et `ra` passent le même
     filtre : une pile écrasée par un texte y mettrait des lettres de ce texte. Restent tels quels l'adresse d'un accès interdit, `sp`,
     le nom de la tâche et le message d'un `abort`. Le prix : ce sont des appels *candidats*, une vieille adresse peut traîner, ou
     celle d'un bloc voisin (2 Ko sont lus sans connaître le bout de la pile).
  3. **Où, pendant le plantage** : la mémoire RTC non initialisée. Rien n'est écrit en flash à ce moment-là. L'éditeur de liens
     (`--wrap=esp_panic_handler`) fait passer par nous avant le gestionnaire d'ESP-IDF, qui reprend ensuite son cours : le texte du
     port série et le redémarrage ne changent pas. Une seconde faute pendant la capture ne la relance pas.
  4. **Ensuite** : le démarrage suivant vérifie la marque, le format et la somme de contrôle, range la trace en NVS (espace
     `diagnostic`) et l'écrit au journal. Seule la dernière est gardée, avec le compte des plantages.
  5. **Lecture** : ligne « PLANTAGE » à chaque démarrage, commande série `plantage`, champ `dernier_plantage` de `GET /api/system`
     (route protégée par l'appairage). Rien à l'écran.
- **Écarté** :
  - *L'image de la mémoire d'ESP-IDF (`esp_core_dump`) en flash* : plus complète, mais elle demande une partition de plus, donc une
    réinstallation par câble (une mise à jour par le Wi-Fi ne change pas la table), dans la zone de la 7B que
    `boards/waveshare-7b/partitions.csv` s'interdit ; et elle recopierait les piles entières, secrets compris, en flash.
  - *La même, envoyée au port série* : c'est déjà l'endroit où personne n'écoute.
- **Limites** : une coupure de courant entre le plantage et le démarrage suivant perd la trace. Un blocage total, que seul le chien de
  garde matériel arrête, n'en laisse pas. Le chien de garde des tâches ne redémarre
  pas l'écran (`CONFIG_ESP_TASK_WDT_PANIC` éteint) : pas de trace non plus. Un plantage tout au début, avant `app_main`, garde le
  numéro 0. Si une interruption plante, le nom est celui de la tâche interrompue.
- **À rouvrir si** : une trace réelle ne suffit pas à retrouver la cause, ou si la table des partitions change pour une autre raison.
