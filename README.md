# PS4 Kit

> Version : 1.3 | Dernière mise à jour : 2026-12-19 19:18 (Europe/Paris)

SDK communautaire pour porter des applications sur PlayStation 4 avec
[OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain).

[Changements](CHANGELOG.md) · [Guide d’intégration](docs/integration.md) · [Documentation](docs/README.md) · [Licence MIT](LICENSE)

```mermaid
flowchart TD
  A[Application C ou C++] --> B[CMake et Clang]
  B --> C[Runtime PS4 Kit]
  C --> D[Services Orbis]
  C --> E[Mesa et VideoOut]
```

## Choisir un parcours

| Objectif | Point de départ |
|---|---|
| Porter une application | [CMake, OpenOrbis et LLVM 21](docs/integration.md) |
| Développer avec Kodi | [Export LLVM 22 et ABI](docs/kodi-sdk.md) |
| Afficher une image | [EGL et GLES](docs/kodi-mesa-native.md) · [VideoOut](docs/kodi-videoout.md) |
| Comprendre les performances | [Mesures GPU](docs/gpu-thread-performance.md) |

## Tester sous Linux ou WSL

Depuis la racine avec Python 3 et Clang 22, sans console ni SDK installé

```bash
bash toolchain/check-runtime.sh
```

Avec un export LLVM 22 déjà préparé, CMake et Ninja

```bash
bash toolchain/check-runtime.sh /chemin/vers/export
```

- [x] Hôte et CI — huit scénarios de fin de thread, espace disque et erreurs.
- [x] Avec export — sélection du compilateur et double compilation de cinq objets.
- [ ] Sur PS4 — valider chaque application avec ses propres scénarios.

Les variables `HOST_CC` et `HOST_CXX` sélectionnent les compilateurs hôtes.
La CI utilise Clang 18 pour ces tests. La cible Kodi conserve LLVM 22.

## Origine

Ce fork poursuit le travail de [iHaiDeeZ/ps4-kit](https://github.com/iHaiDeeZ/ps4-kit).
Les [notes d’intégration](docs/archive/merge-notes/) conservent les crédits
et les paramètres propres aux portages. Les dépendances gardent leurs licences.
