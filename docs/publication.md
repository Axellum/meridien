# Making the repository public

## English · [Français](#version-française)

---

The repository has been public since **08/11/2026**, history included, on the owner's explicit decision. The full checklist, what the history contains and the results of that day: `git show 1e06ccf:docs/publication.md`.

Accepted in the **history** by the owner: MAC addresses of boards, private IP addresses, folder names of the PC. Not accepted anywhere: a secret. None of these belongs in the files of today.

### Before each push

`python tools/controle_publication.py --historique` looks for MAC addresses, personal folders and the value of the secrets you name (`--env <.env> --variable NAME`): these block. In the history, only the value of a named secret blocks; the rest is listed, to be judged. It also lists e-mail addresses, private IP addresses and drive paths, for a human to judge. It does not see inside images. `gitleaks` runs in the CI.

### Before sharing a firmware

A firmware built with a Wi-Fi password contains it in clear. Use `python tools/emballer.py`, which refuses such a build ([installing](installer.md#build)). Publishing a version is the owner's decision, each time.

---

## Version Française

---

Le dépôt est public depuis le **08/11/2026**, historique compris, sur décision explicite du propriétaire. La liste de contrôle entière, ce que contient l'historique et les résultats de ce jour-là : `git show 1e06ccf:docs/publication.md`.

Acceptés dans l'**historique** par le propriétaire : adresses MAC de cartes, adresses IP privées, noms de dossiers du PC. Accepté nulle part : un secret. Rien de tout cela n'a sa place dans les fichiers d'aujourd'hui.

### Avant chaque envoi

`python tools/controle_publication.py --historique` cherche les adresses MAC, les dossiers personnels et la valeur des secrets qu'on lui nomme (`--env <.env> --variable NOM`) : cela bloque. Dans l'historique, seule la valeur d'un secret nommé bloque ; le reste est listé, à juger. Il liste aussi les adresses e-mail, les IP privées et les chemins de lecteur, à juger par un humain. Il ne voit pas dans les images. `gitleaks` tourne dans la CI.

### Avant de partager un firmware

Un firmware compilé avec un mot de passe Wi-Fi le contient en clair. Passer par `python tools/emballer.py`, qui refuse un tel firmware ([installer](installer.md#compiler)). Publier une version est la décision du propriétaire, à chaque fois.
