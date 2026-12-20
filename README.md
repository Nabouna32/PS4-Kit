# PS4 Kit

> Version : 1.10 | Dernière mise à jour : 2026-12-20 23:23 (Europe/Paris)

SDK communautaire C/C++ pour PlayStation 4, basé sur
[OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain).
Le kit est indépendant des applications : il fournit la chaîne de compilation
et le runtime Orbis. Chaque application garde son propre code et ses intégrations.

[Tester sur PC](#tester-sur-pc) · [Porter une application](docs/integration.md) · [Documentation](docs/README.md) · [Changements](CHANGELOG.md) · [Licence MIT](LICENSE)

```mermaid
flowchart TD
    App["Application ou jeu C/C++"] --> Kit["PS4 Kit"]
    Kit --> Runtime["Runtime Orbis : mémoire, fichiers, threads, réseau"]
    Kit --> Graphics["Couche graphique : Mesa / EGL / VideoOut"]
    Runtime --> Console["PlayStation 4"]
    Graphics --> Console
```

Mesa et VideoOut ne sont pas requis par un consommateur sans rendu.
Le choix de la couche graphique ne doit pas changer le contrat des fichiers du runtime.

## Choisir un parcours

| Besoin | Point de départ |
|---|---|
| Porter une application avec le parcours historique LLVM 21 | [Intégration CMake et OpenOrbis](docs/integration.md) |
| Compiler avec le parcours candidat LLVM 22 | [Premier exécutable sans dépendance graphique](docs/profil-llvm22.md) |
| Construire ou vérifier un export LLVM 22 | [Production et vérification](docs/sdk-llvm22.md) |
| Ajouter un rendu EGL/GLES | [Mesa et EGL natif](docs/mesa-native.md) · [VideoOut](docs/videoout.md) |

## Tester sur PC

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

## Origine et licences

Ce fork poursuit le travail de [iHaiDeeZ/ps4-kit](https://github.com/iHaiDeeZ/ps4-kit).
Les [notes d’intégration](docs/archive/merge-notes/) conservent les crédits
et les paramètres historiques. Les composants tiers gardent leurs propres licences.
