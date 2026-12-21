# 🧰 PS4 Kit

> Version : 1.13 | Dernière mise à jour : 2026-12-21 08:04 (Europe/Paris)

SDK communautaire pour développer des applications C et C++ sur PlayStation 4 avec [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain).

> [!NOTE]
> **Préversion en sources.** Retrouvez les [versions publiées](https://github.com/Nabouna32/PS4-Kit/releases) et les [changements en préparation](CHANGELOG.md). Le dépôt ne fournit pas de SDK binaire prêt à installer.

## 🧪 Premier contrôle sur PC

Sous Linux ou WSL2, installe Python 3, Clang 22 et Clang++ 22. Aucun SDK Orbis ni aucune console ne sont nécessaires pour ce premier contrôle. À la racine du dépôt :

```bash
./ps4-kit check
```

La commande vérifie la fin de vie des objets de thread et les informations d’espace disque. Elle se termine avec le code 0 en cas de succès.

L’aide des deux modes est accessible avec `./ps4-kit check --help`.

Avec un export LLVM 22 déjà préparé :

```bash
./ps4-kit check /chemin/vers/export
```

Le premier test utilise les compilateurs de l’hôte ; `HOST_CC` et
`HOST_CXX` les sélectionnent sans changer la cible Orbis. Le second
contrôle aussi la compilation et le lien d’un consommateur de l’export.
**Aucun de ces contrôles ne lance une application sur PS4.**

## 🎛️ Modes de compilation

Les trois modes utilisent le même export et la même ABI. La cible intégrée est la [sonde Videodec2](samples/videodec2-check/README.md), qui précise les prérequis, les mesures et la procédure de test.

```bash
./ps4-kit build debug
./ps4-kit build release
./ps4-kit build qualification
```

La commande affiche un dossier temporaire neuf. Pour choisir la destination, ajouter un chemin absolu encore inexistant. Pour un autre consommateur, employer `./ps4-kit build release -- commande arguments`. La commande reçoit `PS4_KIT_MODE` et `PS4_KIT_MODE_FLAG` (par exemple `-DPS4_KIT_RELEASE=1`). Son script doit appliquer ce drapeau au compilateur et définir sa politique de journalisation. Aucune application existante n’est modifiée automatiquement.

## 🧭 Compiler avec PS4 Kit

Le SDK utilise LLVM 22.1.2 pour toutes les applications. Choisis ensuite les fonctions graphiques nécessaires.

[Premier exécutable](docs/profil-llvm22.md) · [Produire un SDK et migrer](docs/sdk-llvm22.md) · [Intégrer un port](docs/integration.md)

```mermaid
flowchart TD
    A["Application C ou C++"] --> B["Runtime Orbis"]
    A --> C{"Rendu graphique ?"}
    C -->|Non| D["Runtime seul"]
    C -->|Hors écran| E["Mesa et EGL"]
    C -->|Fenêtre native| F["Mesa et EGL avec VideoOut"]
```

Le contrat de fichiers du runtime reste indépendant du rendu. Le [guide technique](docs/README.md) détaille les exports et les options graphiques.

## 📜 Origine et licences

[Licence MIT du Kit](LICENSE) · [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)

Ce fork poursuit le travail de [iHaiDeeZ/ps4-kit](https://github.com/iHaiDeeZ/ps4-kit).
Les [notes d’intégration](docs/archive/merge-notes/) conservent les crédits
et les paramètres historiques. Les composants tiers gardent leurs propres licences.
