"""Garde de pile sur l'ELF du firmware : le chemin d'appels le plus profond de chaque tâche qui compte tient-il dans sa pile ?

Né du débordement du 09/12/2026 (docs/depannage.md) : la tâche main (pile de 8 Ko) descendait de app_main jusqu'au calcul du
soleil de l'accueil B et débordait de 944 o au premier passage de l'écran, à chaque démarrage. Aucune compilation ne le voyait.

Méthode, sur le désassemblage de l'ELF (objdump -d) :
  - la trame de chaque fonction : ses `addi sp,sp,-N` (deux pour une trame de plus de 2 Ko), ou un `li`/`lui` suivi de
    `add sp,sp,reg` pour une très grosse ;
  - ses appels directs : `jal`, `auipc` + `jalr` ;
  - pour chaque chemin du tableau CHEMINS, la somme des trames le long du pire chemin, comparée à la pile de la tâche.

Un chemin est une suite de maillons. De l'un au suivant, le pire chemin d'appels directs quand il existe ; sinon le maillon appelle
le suivant par un pointeur (rappel de minuteur ou d'évènement LVGL) et seule sa trame compte. Après le dernier maillon, le pire
chemin d'appels directs, jusqu'au bout. Un nom désigne toutes les fonctions qui le portent (les `rafraichir` de plusieurs
fichiers, par exemple) : la pire compte.

Limites, à connaître avant de croire un « tient » :
  - les appels par pointeur qui ne sont pas des maillons déclarés ne sont pas suivis (d'autres rappels LVGL, fonctions virtuelles) ;
  - les tableaux de taille variable sur la pile (`sub sp,sp,reg`) ne sont pas comptés ;
  - une récursion est coupée au premier retour (le dessin de LVGL descend dans l'arbre des objets : chaque niveau d'enfants ajoute
    ses trames, que ce calcul ne compte qu'une fois) ;
  - les chemins de panique (assert, abort) sont exclus : ils redémarrent la carte de toute façon.
La marge sur la carte, elle, est écrite au journal série (« pile de la tâche main », « pile de la tâche taskLVGL »).

Usage : python tools/pile_statique.py build/meridien.elf [--objdump riscv32-esp-elf-objdump] [--cxxfilt riscv32-esp-elf-c++filt]
        python tools/pile_statique.py --essai      (contrôle du calcul sur un désassemblage écrit à la main)
Code de sortie : 0 si tout tient, 1 si un chemin dépasse, 2 si l'ELF, un outil ou un maillon manque.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

sys.setrecursionlimit(20000)  # les chaînes d'appels du firmware dépassent la limite par défaut (1000)

RACINE = Path(__file__).resolve().parents[1]

# Ce qui reste sous le pire chemin : le cadre de départ de la tâche (FreeRTOS), le contexte qu'une interruption pose sur la pile de
# la tâche avant de passer sur la sienne, et l'imprécision de l'analyse. Mesuré le 09/12/2026 sur la 7B : 64 o entre la somme des
# trames de main_task à position_du_soleil et le pointeur de pile relevé au plantage.
RESERVE = 512

# Fonctions de panique : un chemin qui y entre finit par un redémarrage, sa profondeur ne compte pas.
PANIQUE = {"__assert_func", "abort", "esp_system_abort", "panic_abort", "esp_panic_handler", "__stack_chk_fail"}


@dataclass(frozen=True)
class Chemin:
    nom: str
    tache: str  # "main" (CONFIG_ESP_MAIN_TASK_STACK_SIZE) ou "lvgl" (task_stack de lvgl_port_init, boards/*)
    maillons: tuple[str, ...]


# Les chemins gardés. Noms démanglés (c++filt), sans les arguments quand ils n'en ont pas besoin pour être uniques.
CHEMINS = (
    # Tout ce que la tâche main appelle directement : réglages, carte, cache météo, construction de l'écran et son premier passage
    # (ecran_principal_creer -> rafraichir -> accueil B -> calcul du soleil : le chemin du débordement), lancement des tâches.
    Chemin("tâche main", "main", ("main_task",)),
    # La première image, dessinée par la tâche main (lv_refr_now dans app_main) : les rappels de dessin de l'accueil.
    Chemin(
        "tâche main, première image",
        "main",
        ("main_task", "lv_refr_now", "lv_event_send", "ecran::principal::sur_dessin(_lv_event_t*)"),
    ),
    # Le passage de l'écran principal deux fois par seconde (et ceux des autres pages, tous nommés `rafraichir`).
    Chemin(
        "tâche LVGL, minuteurs",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::(anonymous namespace)::rafraichir(_lv_timer_t*)"),
    ),
    # Un toucher de la frise des heures qui ouvre la page « 72 heures » (ADR-0033) : composition du ciel, calcul du soleil, image.
    Chemin(
        "tâche LVGL, toucher vers la page 72 heures",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_event_send",
            "ecran::principal::sur_toucher(_lv_event_t*)",
            "ui_ciel72_ouvrir(ecran::visuel::Previsions const*)",
        ),
    ),
    # Les dessins de l'accueil à chaque image.
    Chemin(
        "tâche LVGL, dessins de l'accueil",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "lv_display_refr_timer",
            "lv_event_send",
            "ecran::principal::sur_dessin(_lv_event_t*)",
        ),
    ),
    # Un toucher d'une colonne de la frise des jours qui ouvre la fenêtre de ce jour (ADR-0038) : composition du jour et de son ciel,
    # calcul du soleil, tampon du ciel ; sans jour, la page « 14 jours » à la place (ui_jour_ouvrir l'appelle directement).
    Chemin(
        "tâche LVGL, toucher vers la fenêtre d'un jour",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_event_send",
            "ecran::principal::sur_toucher(_lv_event_t*)",
            "ui_jour_ouvrir(ecran::visuel::Previsions const*, int)",
        ),
    ),
    # « Les 14 jours › » de la fenêtre d'un jour, qui la ferme et ouvre la page « 14 jours » (ADR-0034) : composition des colonnes,
    # calcul du soleil, formes.
    Chemin(
        "tâche LVGL, fenêtre d'un jour vers la page 14 jours",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_event_send",
            "ecran::(anonymous namespace)::sur_bouton_14_jours(_lv_event_t*)",
            "ecran::(anonymous namespace)::vers_14_jours()",
            "ui_jours14_ouvrir(ecran::visuel::Previsions const*)",
        ),
    ),
    # Les dessins de la fenêtre d'un jour : le ciel posé, la pluie, les repères, les températures, la lumière, le vent, les tuiles.
    Chemin(
        "tâche LVGL, dessins de la fenêtre d'un jour",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "lv_display_refr_timer",
            "lv_event_send",
            "ecran::(anonymous namespace)::dessiner_fenetre(_lv_event_t*)",
        ),
    ),
    # Le minuteur de la fenêtre d'un jour (deux fois par seconde) : lecture du lieu et de l'heure, recomposition à une nouvelle réponse,
    # estompe du passé d'aujourd'hui refaite quand le présent avance.
    Chemin(
        "tâche LVGL, minuteur de la fenêtre d'un jour",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::(anonymous namespace)::rafraichir_fenetre(_lv_timer_t*)"),
    ),
    # Les dessins de la page « 14 jours » : formes, voile, courbes, icônes, textes.
    Chemin(
        "tâche LVGL, dessins de la page 14 jours",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "lv_display_refr_timer",
            "lv_event_send",
            "ecran::jours14::(anonymous namespace)::dessiner_page(_lv_event_t*)",
        ),
    ),
    # Le minuteur de la page « 14 jours » (deux fois par seconde) : lecture du lieu et de l'heure, recomposition à une nouvelle réponse.
    Chemin(
        "tâche LVGL, minuteur de la page 14 jours",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::(anonymous namespace)::rafraichir_page(_lv_timer_t*)"),
    ),
    # Les minuteurs des pages Alertes et Mer (deux fois par seconde) : relire, comparer, refaire les cartes ou reposer la mer.
    Chemin(
        "tâche LVGL, minuteur de la page des alertes",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::(anonymous namespace)::rafraichir_alertes(_lv_timer_t*)"),
    ),
    Chemin(
        "tâche LVGL, minuteur de la page mer",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::(anonymous namespace)::rafraichir_mer(_lv_timer_t*)"),
    ),
    # Le glissé des frises de l'accueil B (ADR-0035) : le doigt bouge (au début du glissé, les formes refaites et la carte de la frise
    # recuite sans elle ; ensuite, la frise reposée à son décalage), le doigt se lève (alignée, recuite avec elle).
    Chemin(
        "tâche LVGL, glissé d'une frise (le doigt bouge)",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_event_send",
            "ecran::principal::sur_toucher(_lv_event_t*)",
            "ecran::principal::glisse_bouger(int, int)",
        ),
    ),
    Chemin(
        "tâche LVGL, glissé d'une frise (le doigt se lève)",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_event_send",
            "ecran::principal::sur_toucher(_lv_event_t*)",
            "ecran::principal::glisse_lever()",
        ),
    ),
    # Le doigt se pose : la frise lâchée il y a un instant, encore sous le calque, revient tout de suite s'il se pose sur l'autre frise
    # (ses formes refaites, sa carte recuite).
    Chemin(
        "tâche LVGL, glissé d'une frise (le doigt se pose)",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_event_send",
            "ecran::principal::sur_toucher(_lv_event_t*)",
            "ecran::principal::glisse_poser(int, int)",
        ),
    ),
    # Le calque du glissé (ADR-0035) : la minuterie qui prépare une tranche de bande (ciel, verre, formes, icônes et textes de ses
    # colonnes, dessinés dans l'image de la bande), celle qui fait revenir la frise lâchée sous le calque (formes refaites, carte
    # recuite), et l'échelle dessinée sur la bande à chaque mouvement (courbes, points, températures, voile).
    Chemin(
        "tâche LVGL, tranche d'une bande du calque",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::principal::(anonymous namespace)::sur_tranches(_lv_timer_t*)"),
    ),
    # sur_rendu finit par un saut (appel terminal) vers rendre_frise, que le calcul ne suit pas : rendre_frise est un maillon.
    Chemin(
        "tâche LVGL, la frise revient sous le calque",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "ecran::principal::(anonymous namespace)::sur_rendu(_lv_timer_t*)",
            "ecran::principal::(anonymous namespace)::rendre_frise()",
        ),
    ),
    Chemin(
        "tâche LVGL, échelle dessinée sur le calque",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "lv_display_refr_timer",
            "lv_event_send",
            "ecran::principal::(anonymous namespace)::sur_dessin_echelle(_lv_event_t*)",
        ),
    ),
    # Le repeint de la frise qui suit le doigt : ses formes dessinées en direct sur le fond, puis la zone (texte, courbes, voile).
    Chemin(
        "tâche LVGL, formes de la frise qui glisse",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "lv_display_refr_timer",
            "lv_event_send",
            "ecran::principal::sur_dessin_fond_b(_lv_event_t*)",
        ),
    ),
    # La commande série « frises » (mesure_frises.cpp), lancée par lv_async_call : les bandes du calque préparées et le doigt simulé
    # par le vrai chemin du glissé, puis chaque repeint qu'elle force (lv_refr_now) avec les dessins de l'accueil.
    Chemin(
        "tâche LVGL, mesure « frises » (doigt simulé)",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::(anonymous namespace)::mesurer(void*)"),
    ),
    Chemin(
        "tâche LVGL, mesure « frises » (repeint)",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "ecran::(anonymous namespace)::mesurer(void*)",
            "lv_refr_now",
            "lv_event_send",
            "ecran::principal::sur_dessin(_lv_event_t*)",
        ),
    ),
    # Les commandes série « glisse_a » / « glisse_b » (lv_async_call) : la frise revient sous un calque affiché, les bandes redemandées.
    Chemin(
        "tâche LVGL, bascule de l'échelle du calque",
        "lvgl",
        ("lvgl_port_task", "lv_timer_handler", "ecran::(anonymous namespace)::basculer_glisse(void*)"),
    ),
    Chemin(
        "tâche LVGL, mesure « frises » (repeint au calque)",
        "lvgl",
        (
            "lvgl_port_task",
            "lv_timer_handler",
            "ecran::(anonymous namespace)::mesurer(void*)",
            "lv_refr_now",
            "lv_event_send",
            "ecran::principal::(anonymous namespace)::sur_dessin_echelle(_lv_event_t*)",
        ),
    ),
)

_FONCTION = re.compile(r"^([0-9a-f]{8}) <([^>]+)>:$")
_ADDI_SP = re.compile(r"\taddi\tsp,sp,(-?\d+)\b")
_CHARGE = re.compile(r"\t(li|lui)\t(\w+),(-?(?:0x)?[0-9a-f]+)\b")
_ADD_SP = re.compile(r"\tadd\tsp,sp,(\w+)\b")
_APPEL = re.compile(r"\t(?:jal|jalr)\t.*?([0-9a-f]{8}) <([^>+]+)>")


@dataclass
class Programme:
    trame: dict[str, int]  # clé : "nom@adresse"
    appels: dict[str, set[str]]
    demangle: dict[str, str]  # clé -> nom démanglé (sans l'adresse)


def lire_desassemblage(texte: str) -> tuple[dict[str, int], dict[str, set[str]]]:
    """Trames et appels directs de chaque fonction d'un désassemblage RISC-V (objdump -d --no-show-raw-insn)."""
    trame: dict[str, int] = {}
    appels: dict[str, set[str]] = {}
    courante = None
    charges: dict[str, int] = {}
    for ligne in texte.splitlines():
        m = _FONCTION.match(ligne)
        if m:
            courante = f"{m.group(2)}@{m.group(1)}"
            trame.setdefault(courante, 0)
            appels.setdefault(courante, set())
            charges = {}
            continue
        if courante is None or "\t" not in ligne:
            continue
        m = _ADDI_SP.search(ligne)
        if m and int(m.group(1)) < 0:
            trame[courante] += -int(m.group(1))
        m = _CHARGE.search(ligne)
        if m:
            valeur = int(m.group(3), 0)
            if m.group(1) == "lui":
                valeur = (valeur << 12) & 0xFFFFFFFF
            charges[m.group(2)] = valeur - (1 << 32) if valeur & 0x80000000 else valeur
        else:
            m = _ADD_SP.search(ligne)
            if m and m.group(1) in charges and charges[m.group(1)] < 0:
                trame[courante] += -charges[m.group(1)]
        m = _APPEL.search(ligne)
        if m:
            cible = f"{m.group(2)}@{m.group(1)}"
            if cible != courante:
                appels[courante].add(cible)
    return trame, appels


def demangler(cles: list[str], cxxfilt: str | None) -> dict[str, str]:
    noms = [c.split("@")[0] for c in cles]
    if cxxfilt:
        sortie = subprocess.run([cxxfilt], input="\n".join(noms), capture_output=True, text=True, check=True).stdout
        noms = sortie.splitlines()
    return dict(zip(cles, noms))


def nom_court(nom_complet: str) -> str:
    """« ecran::f(int) [clone .part.0] » -> « ecran::f(int) », « lv_timer_handler.part.0 » -> « lv_timer_handler » : les copies
    qu'a faites l'optimiseur portent le nom de leur fonction, et un maillon les désigne toutes."""
    nom = re.sub(r" \[clone [^\]]+\]", "", nom_complet)
    return re.sub(r"(\.(?:part|constprop|isra|cold|lto_priv)\.\d+)+$", "", nom)


class Analyse:
    def __init__(self, programme: Programme) -> None:
        self.p = programme
        self._profond: dict[str, tuple[int, tuple[str, ...]]] = {}

    def trouver(self, nom: str) -> list[str]:
        """Les fonctions qui portent ce nom : nom de symbole, nom démanglé complet, ou nom démanglé sans arguments."""
        trouvees = []
        for cle, complet in self.p.demangle.items():
            symbole = cle.split("@")[0]
            court = nom_court(complet)
            if nom in (symbole, complet, court) or court.split("(")[0] == nom:
                trouvees.append(cle)
        return trouvees

    def _exclue(self, cle: str) -> bool:
        return cle.split("@")[0] in PANIQUE

    def profondeur(self, cle: str, en_cours: set[str] | None = None) -> tuple[int, tuple[str, ...]]:
        """Pire chemin d'appels directs depuis `cle`, sa trame comprise."""
        if cle in self._profond:
            return self._profond[cle]
        en_cours = en_cours if en_cours is not None else set()
        en_cours.add(cle)
        pire: tuple[int, tuple[str, ...]] = (0, ())
        for appel in self.p.appels.get(cle, ()):
            if appel in en_cours or self._exclue(appel):
                continue
            candidat = self.profondeur(appel, en_cours)
            if candidat[0] > pire[0]:
                pire = candidat
        en_cours.discard(cle)
        resultat = (self.p.trame.get(cle, 0) + pire[0], (cle,) + pire[1])
        self._profond[cle] = resultat
        return resultat

    def vers(self, depart: str, arrivees: set[str]) -> tuple[int, tuple[str, ...]] | None:
        """Pire chemin d'appels directs de `depart` jusqu'à l'une des `arrivees`, sans la trame de l'arrivée."""
        memo: dict[str, tuple[int, tuple[str, ...]] | None] = {}

        def descendre(cle: str, en_cours: set[str]) -> tuple[int, tuple[str, ...]] | None:
            if cle in arrivees:
                return (0, ())
            if cle in memo:
                return memo[cle]
            en_cours.add(cle)
            pire = None
            for appel in self.p.appels.get(cle, ()):
                if appel in en_cours or self._exclue(appel):
                    continue
                suite = descendre(appel, en_cours)
                if suite is not None and (pire is None or suite[0] > pire[0]):
                    pire = suite
            en_cours.discard(cle)
            resultat = None if pire is None else (self.p.trame.get(cle, 0) + pire[0], (cle,) + pire[1])
            memo[cle] = resultat
            return resultat

        return descendre(depart, set())

    def chemin(self, maillons: tuple[str, ...]) -> tuple[int, list[str]]:
        """Profondeur du pire chemin le long des maillons, et ce chemin (une ligne par fonction)."""
        groupes = []
        for nom in maillons:
            cles = self.trouver(nom)
            if not cles:
                raise LookupError(f"maillon introuvable dans l'ELF : {nom}")
            groupes.append(cles)
        # Programmation dynamique sur les maillons : meilleur[cle] = pire profondeur pour arriver AU DÉBUT de cette fonction.
        meilleur: dict[str, tuple[int, list[str]]] = {cle: (0, []) for cle in groupes[0]}
        for suivants in groupes[1:]:
            nouveau: dict[str, tuple[int, list[str]]] = {}
            for cle, (base, trace) in meilleur.items():
                for arrivee in suivants:
                    direct = self.vers(cle, {arrivee})
                    if direct is None:  # `cle` appelle `arrivee` par un pointeur : seule sa trame est sur la pile
                        gain, passage = self.p.trame.get(cle, 0), (cle,)
                    else:
                        gain, passage = direct
                    total = base + gain
                    if arrivee not in nouveau or total > nouveau[arrivee][0]:
                        nouveau[arrivee] = (total, trace + list(passage))
            meilleur = nouveau
        pire_total, pire_trace = -1, []
        for cle, (base, trace) in meilleur.items():
            gain, passage = self.profondeur(cle)
            if base + gain > pire_total:
                pire_total, pire_trace = base + gain, trace + list(passage)
        return pire_total, pire_trace


def pile_main(racine: Path) -> int:
    for chemin in (racine / "build" / "config" / "sdkconfig.h", racine / "sdkconfig"):
        if chemin.exists():
            m = re.search(r"CONFIG_ESP_MAIN_TASK_STACK_SIZE[ =](\d+)", chemin.read_text(encoding="utf-8"))
            if m:
                return int(m.group(1))
    raise LookupError("CONFIG_ESP_MAIN_TASK_STACK_SIZE introuvable (build/config/sdkconfig.h, sdkconfig)")


def pile_lvgl(racine: Path) -> int:
    """La plus petite `task_stack` donnée à lvgl_port_init par les couches carte (components/bsp_*/*.c)."""
    valeurs = []
    for source in sorted(racine.glob("components/bsp_*/*.c")):
        valeurs += [int(v) for v in re.findall(r"\.task_stack\s*=\s*(\d+)", source.read_text(encoding="utf-8"))]
    if not valeurs:
        raise LookupError("task_stack de lvgl_port_init introuvable dans components/bsp_*/*.c")
    return min(valeurs)


def verifier(
    analyse: Analyse, budgets: dict[str, int], chemins: tuple[Chemin, ...] = CHEMINS, detail: bool = False
) -> int:
    depasse = False
    for c in chemins:
        profondeur, trace = analyse.chemin(c.maillons)
        budget = budgets[c.tache]
        marge = budget - RESERVE - profondeur
        etat = "tient" if marge >= 0 else "DÉPASSE"
        print(f"{etat} : {c.nom} : {profondeur} o au pire + réserve {RESERVE} o, pile {budget} o, marge {marge} o")
        if marge < 0:
            depasse = True
        if marge < 0 or detail:
            cumul = 0
            for cle in trace:
                cumul += analyse.p.trame.get(cle, 0)
                print(f"    {analyse.p.trame.get(cle, 0):6d} {cumul:6d}  {analyse.p.demangle.get(cle, cle)[:150]}")
    return 1 if depasse else 0


def outil(nom: str, donne: str | None) -> str | None:
    return donne or shutil.which(nom)


_ESSAI = """\
40000000 <main_task>:
40000000:\taddi\tsp,sp,-32
40000004:\tjal\t40000100 <app_main>
40000100 <app_main>:
40000100:\taddi\tsp,sp,-112
40000104:\tjal\t40000200 <grosse>
40000108:\tjal\t40000400 <__assert_func>
4000010c:\tjal\t40000500 <rappel>
40000200 <grosse>:
40000200:\taddi\tsp,sp,-2032
40000204:\taddi\tsp,sp,-1680
40000208:\tauipc\tra,0x0
4000020c:\tjalr\t248(ra) # 40000300 <feuille>
40000300 <feuille>:
40000300:\tlui\tt0,0xfffff
40000304:\tadd\tsp,sp,t0
40000308:\tjal\t40000200 <grosse>
40000400 <__assert_func>:
40000400:\taddi\tsp,sp,-9000
40000500 <rappel>:
40000500:\taddi\tsp,sp,-16
"""


def essai() -> int:
    """Le calcul sur un désassemblage écrit à la main : trames, deux addi, lui + add, récursion coupée, panique exclue."""
    trame, appels = lire_desassemblage(_ESSAI)
    programme = Programme(trame, appels, {c: c.split("@")[0] for c in trame})
    a = Analyse(programme)
    attendu = {"main_task@40000000": 32, "grosse@40000200": 3712, "feuille@40000300": 4096}
    for cle, valeur in attendu.items():
        assert trame[cle] == valeur, (cle, trame[cle], valeur)
    profondeur, _ = a.chemin(("main_task",))
    assert profondeur == 32 + 112 + 3712 + 4096, profondeur  # la récursion feuille -> grosse est coupée, l'assert exclu
    # Maillon atteint par appels directs : main_task -> app_main -> rappel.
    profondeur, _ = a.chemin(("main_task", "rappel"))
    assert profondeur == 32 + 112 + 16, profondeur
    seul = (Chemin("essai", "main", ("main_task",)),)
    assert verifier(a, {"main": 7952 + RESERVE, "lvgl": 0}, seul) == 0
    assert verifier(a, {"main": 7952 + RESERVE - 1, "lvgl": 0}, seul) == 1
    # Un maillon que le précédent n'atteint pas par appel direct : appel par pointeur, seule la trame du précédent compte.
    profondeur, _ = a.chemin(("grosse", "rappel"))
    assert profondeur == 3712 + 16, profondeur
    assert nom_court("lv_timer_handler.part.0") == "lv_timer_handler"
    assert nom_court("ecran::f(int) [clone .constprop.0]") == "ecran::f(int)"
    print("essai : calcul conforme")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Garde de pile sur l'ELF du firmware (tâche main, tâche LVGL).")
    parser.add_argument("elf", nargs="?", type=Path)
    parser.add_argument("--objdump")
    parser.add_argument("--cxxfilt")
    parser.add_argument("--racine", type=Path, default=RACINE, help="dépôt (sdkconfig, couches carte)")
    parser.add_argument("--essai", action="store_true")
    parser.add_argument("--detail", action="store_true", help="écrit aussi le pire chemin de ceux qui tiennent")
    args = parser.parse_args()
    if args.essai:
        return essai()
    if args.elf is None or not args.elf.exists():
        print(f"ELF introuvable : {args.elf}")
        return 2
    objdump = outil("riscv32-esp-elf-objdump", args.objdump)
    cxxfilt = outil("riscv32-esp-elf-c++filt", args.cxxfilt)
    if objdump is None or cxxfilt is None:
        print("riscv32-esp-elf-objdump ou riscv32-esp-elf-c++filt introuvable (environnement ESP-IDF chargé ?)")
        return 2
    texte = subprocess.run(
        [objdump, "-d", "--no-show-raw-insn", str(args.elf)], capture_output=True, text=True, check=True
    ).stdout
    trame, appels = lire_desassemblage(texte)
    analyse = Analyse(Programme(trame, appels, demangler(list(trame), cxxfilt)))
    try:
        budgets = {"main": pile_main(args.racine), "lvgl": pile_lvgl(args.racine)}
        return verifier(analyse, budgets, detail=args.detail)
    except LookupError as erreur:
        print(erreur)
        return 2


if __name__ == "__main__":
    sys.exit(main())
