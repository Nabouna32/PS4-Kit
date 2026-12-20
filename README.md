# 🧰 PS4 Kit

> Version : 1.11 | Dernière mise à jour : 2026-12-21 00:54 (Europe/Paris)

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

## 🧭 Choisir son profil

| Profil | Quand l’utiliser |
|---|---|
| [LLVM 21](docs/integration.md) | Parcours historique par défaut pour intégrer le Kit avec CMake. |
| [LLVM 22](docs/profil-llvm22.md) | Profil candidat à sélectionner explicitement pour un premier exécutable. |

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
