# Security

## English · [Français](#version-française)

---

Meridien is a personal project, shared in case it is useful. There is no promise of support, of a fix or of a reply time. No version has been released yet: only `main` is looked at.

### Reporting a problem

Do not post a security problem, a key or a password in a public issue. Use GitHub's private vulnerability reporting (the *Security* tab, “Report a vulnerability”), enabled on the repository on 08/11/2026 (read back through the GitHub API); if it is not offered to you, contact the owner through their GitHub profile, [github.com/Axellum](https://github.com/Axellum).

### Known limits

These are things the project does **not** do, written down so that nobody is surprised. None of them is hidden in the code.

| Limit | What it means | Seen on |
|---|---|---|
| **The Wi-Fi password and the settings are stored in the flash without encryption.** | NVS encryption, flash encryption and secure boot are not enabled (no such option in `sdkconfig.defaults` nor in the board settings). Whoever holds the board can read them with `esptool read-flash`. [ADR-0003](docs/decisions/0003-reglages-par-page-web-et-meteo-open-meteo.md) plans encrypted NVS for the secrets: **not done**, and the choice of scheme is the owner's. | read in the configuration files and in `main/reseau.cpp` (key `mdp`), 07/11/2026; no board needed |
| **The settings page is served over plain local HTTP.** | It sits behind a 6-digit pairing code shown on the device's screen (5 wrong codes lock it for 60 s, doubling with each further series up to 1 hour; from the 3rd series in a row the code changes on the screen; the lock is global, and "New code" on the screen lifts it and closes every session; at most 4 sessions, kept in RAM). Nothing is encrypted on the way: anyone on the same Wi-Fi can read what is typed in the page, the Wi-Fi password and the API keys included. Use it on a network you trust. What it does guard against: a request whose `Host` header does not name the device (its IP address or `ecran-xxxx.local`) is refused with `403` (DNS rebinding), and the page runs under a strict content policy (only the device's own script and style, no inline code, no framing). Contract: [docs/api-reglages.md](docs/api-reglages.md) (§1 rules 9 and 10, §12). | `main/serveur_web.cpp` (`httpd_start`, no TLS), the contract above, 07/11/2026; `Host` check and content policy: tested on the PC and with the Playwright run-through against the fake device, 11/11/2026, **not yet observed on a board** |
| **A binary built with the local Wi-Fi settings contains them in clear.** | `tools/preparer_wifi.ps1` can write the network name and password into the build (they never go through git). The binary then carries them as plain text. **Never share such a binary**; build without them for anything you give away. | `main/identifiants_wifi.h.in`, `tools/preparer_wifi.ps1` |
| **The radio coprocessor (ESP32-C6) is never updated.** | The project pins the Wi-Fi link to the version that works with the C6 as it comes from the factory, and never proposes to update it (an update that fails can leave the screen unusable). Flaws of that firmware are not patched here. | [AGENTS.md](AGENTS.md) rule 7, [THIRD_PARTY.md](THIRD_PARTY.md) |
| **Third-party services see your requests.** | The weather comes from Vigie, the author's own service (`/v1/point` every 10 minutes with the « Automatique » source, the default), from Open-Meteo when Vigie does not answer (its free API is for non-commercial use only), or from Open-Meteo, MET Norway or the NWS when you choose them; while the official alerts are on (the default), Vigie also receives `/v1/vigilances` every 15 minutes and `/v1/climate/normals` once a day. Each of them sees the IP address of your connection and a rounded position, never the exact one: the node of Vigie's 0.05° grid (about 5 km) for Vigie, two decimals (about 1 km) for the others ([ADR-0047](docs/decisions/0047-la-position-envoyee-est-le-noeud.md)); the serial log writes no coordinate. The city search sends the typed text to Open-Meteo's geocoding service. A speech or language service you configure receives its key and your requests over HTTPS. The key never leaves the device otherwise (rule 1 of the contract above). | [README](README.md#licence-and-credits), [docs/api-reglages.md](docs/api-reglages.md); rounding: `components/core/include/ecran/position_envoyee.hpp` and its host test `test/host/test_position_envoyee.cpp`, 21/12/2026, **not yet observed on a board** |

---

## Version Française

---

Meridien est un projet personnel, partagé au cas où il servirait. Aucune promesse de support, de correction ni de délai de réponse. Aucune version n'est sortie : seul `main` est regardé.

### Signaler un problème

Ne postez pas un problème de sécurité, une clé ou un mot de passe dans une issue publique. Utilisez le signalement privé de vulnérabilités de GitHub (onglet *Security*, « Report a vulnerability »), activé sur le dépôt le 08/11/2026 (relu par l'API de GitHub) ; s'il ne vous est pas proposé, contactez le propriétaire par son profil GitHub, [github.com/Axellum](https://github.com/Axellum).

### Limites connues

Ce sont des choses que le projet **ne fait pas**, écrites pour que personne ne soit surpris. Aucune n'est cachée dans le code.

| Limite | Ce que cela veut dire | Vu sur |
|---|---|---|
| **Le mot de passe Wi-Fi et les réglages sont gardés dans la flash sans chiffrement.** | Le chiffrement de la NVS, celui de la flash et le démarrage sécurisé ne sont pas activés (aucune option de ce genre dans `sdkconfig.defaults` ni dans les réglages des cartes). Qui tient la carte peut les lire avec `esptool read-flash`. L'[ADR-0003](docs/decisions/0003-reglages-par-page-web-et-meteo-open-meteo.md) prévoit une NVS chiffrée pour les secrets : **pas fait**, et le choix du schéma revient au propriétaire. | lu dans les fichiers de configuration et dans `main/reseau.cpp` (clé `mdp`), 07/11/2026 ; aucune carte nécessaire |
| **La page de réglages est servie en HTTP local simple.** | Elle est derrière un code d'appairage à 6 chiffres affiché sur l'écran de l'appareil (5 codes faux la verrouillent 60 s, durée doublée à chaque nouvelle série jusqu'à 1 h ; à partir de la 3e série de suite le code change à l'écran ; le verrou est global, et « Nouveau code » sur l'écran le lève et ferme toutes les sessions ; 4 sessions au plus, gardées en RAM). Rien n'est chiffré en route : toute personne sur le même Wi-Fi peut lire ce qu'on tape dans la page, mot de passe Wi-Fi et clés d'API compris. À utiliser sur un réseau de confiance. Ce dont elle se protège : une requête dont l'en-tête `Host` ne nomme pas l'appareil (son adresse IP ou `ecran-xxxx.local`) est refusée par un `403` (rebinding DNS), et la page tourne sous une politique de contenu stricte (seuls le script et le style de l'appareil, aucun code en ligne, aucun cadre). Contrat : [docs/api-reglages.md](docs/api-reglages.md) (§1 règles 9 et 10, §12). | `main/serveur_web.cpp` (`httpd_start`, sans TLS), le contrat ci-dessus, 07/11/2026 ; contrôle de `Host` et politique de contenu : testés sur le PC et par le parcours Playwright contre le faux appareil, 11/11/2026, **pas encore constatés sur une carte** |
| **Un binaire compilé avec les réglages Wi-Fi locaux les contient en clair.** | `tools/preparer_wifi.ps1` peut écrire le nom et le mot de passe du réseau dans la compilation (ils ne passent jamais par git). Le binaire les porte alors en texte lisible. **Ne partagez jamais un tel binaire** ; compilez sans eux tout ce que vous donnez. | `main/identifiants_wifi.h.in`, `tools/preparer_wifi.ps1` |
| **Le coprocesseur radio (ESP32-C6) n'est jamais mis à jour.** | Le projet épingle la liaison Wi-Fi à la version qui marche avec le C6 tel qu'il sort d'usine, et ne propose jamais de le mettre à jour (une mise à jour ratée peut laisser l'écran inutilisable). Les défauts de ce micrologiciel ne sont pas corrigés ici. | [AGENTS.md](AGENTS.md) règle 7, [THIRD_PARTY.md](THIRD_PARTY.md) |
| **Des services tiers voient vos requêtes.** | La météo vient de Vigie, le service de l'auteur (`/v1/point` toutes les 10 minutes avec la source « Automatique », le défaut), d'Open-Meteo quand Vigie ne répond pas (son API gratuite est réservée à un usage non commercial), ou d'Open-Meteo, de MET Norway ou du NWS quand vous les choisissez ; tant que les alertes officielles sont actives (le défaut), Vigie reçoit aussi `/v1/vigilances` toutes les 15 minutes et `/v1/climate/normals` une fois par jour. Chacun voit l'adresse IP de votre connexion et une position arrondie, jamais la position exacte : le nœud de la grille de 0,05 ° de Vigie (environ 5 km) pour Vigie, deux décimales (environ 1 km) pour les autres ([ADR-0047](docs/decisions/0047-la-position-envoyee-est-le-noeud.md)) ; le journal série n'écrit aucune coordonnée. La recherche de ville envoie le texte tapé au service de géocodage d'Open-Meteo. Un service de voix ou de langage que vous configurez reçoit sa clé et vos requêtes en HTTPS. La clé ne sort jamais de l'appareil autrement (règle 1 du contrat ci-dessus). | [README](README.md#licence-et-crédits), [docs/api-reglages.md](docs/api-reglages.md) ; arrondi : `components/core/include/ecran/position_envoyee.hpp` et son test `test/host/test_position_envoyee.cpp`, 21/12/2026, **pas encore constaté sur une carte** |
