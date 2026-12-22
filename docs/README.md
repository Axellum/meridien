# Documentation

## English · [Français](#version-française)

---

| I want to… | Read |
|---|---|
| install Meridien on my board | [Installing](installer.md) |
| know what works, and on which board | [Compatibility](compatibilite.md) |
| understand how it is built | [Architecture](architecture.md), then the [decisions](decisions/README.md) |
| start my own ESP32 + LVGL 9 screen from this code | [Starting from Meridien](reprendre-le-projet.md) |
| fix a symptom already seen | [Troubleshooting](depannage.md): symptom → cause → solution |
| find the pins and traps of a board | [Waveshare 7B](carte-7b.md), [Tab5](carte-tab5.md) |
| install the development tools, read the CI | [Tools](outils.md) |
| talk to the settings page of the device | [Settings API](api-reglages.md), [the page and its fake device](../web/README.md) |
| know what comes next | [Plan](plan.md) (in French) |
| check a licence, or the security limits | [THIRD_PARTY.md](../THIRD_PARTY.md), [SECURITY.md](../SECURITY.md) |
| see measurements, or where a fact comes from | [`mesures/`](mesures/), [`recherche/`](recherche/) (dated working notes, in French) |

Two pages are kept for the record: [the switch to a public repository](publication.md) and [what the project cost](cout.md).

### Reading rules

- **“Observed”** = seen on the board. **“Written, not tested on a board”** = the code exists, nothing was seen on the hardware. **“Not verified”** = neither.
- A decision that looks strange is probably explained in a [decision](decisions/README.md) or in [troubleshooting](depannage.md): check before “fixing” it.
- When the code and a document disagree, the code wins: fix the document.

---

## Version Française

---

| Je veux… | À lire |
|---|---|
| installer Méridien sur ma carte | [Installer](installer.md#version-française) |
| savoir ce qui marche, et sur quelle carte | [Compatibilité](compatibilite.md#version-française) |
| comprendre comment c'est construit | [Architecture](architecture.md#version-française), puis les [décisions](decisions/README.md) |
| partir de ce code pour mon écran ESP32 + LVGL 9 | [Partir de Meridien](reprendre-le-projet.md#version-française) |
| corriger un symptôme déjà vu | [Dépannage](depannage.md#version-française) : symptôme → cause → solution |
| retrouver les broches et les pièges d'une carte | [Waveshare 7B](carte-7b.md#version-française), [Tab5](carte-tab5.md) |
| installer les outils de développement, lire la CI | [Outils](outils.md) |
| parler à la page de réglages de l'appareil | [API de réglages](api-reglages.md), [la page et son faux appareil](../web/README.md) |
| savoir ce qui vient ensuite | [Plan](plan.md) |
| vérifier une licence ou les limites de sécurité | [THIRD_PARTY.md](../THIRD_PARTY.md), [SECURITY.md](../SECURITY.md#version-française) |
| voir des mesures, ou d'où vient un fait | [`mesures/`](mesures/), [`recherche/`](recherche/) (notes de travail datées) |

Deux pages gardées pour mémoire : [le passage du dépôt en public](publication.md#version-française) et [ce que le projet a coûté](cout.md).

### Règles de lecture

- **« Constaté »** = vu sur la carte. **« Écrit, non testé sur carte »** = le code existe, rien n'a été vu sur le matériel. **« Non vérifié »** = ni l'un ni l'autre.
- Une décision qui semble étrange est probablement expliquée dans une [décision](decisions/README.md) ou dans le [dépannage](depannage.md#version-française) : vérifier avant de « corriger ».
- Quand le code et un document divergent, le code gagne : corriger le document.
