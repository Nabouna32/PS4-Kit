# PS4 Kit — Journal des changements

[Accueil](README.md) · [Guide d’intégration](docs/integration.md)

## Non publié

### Ajouts

- [Commande `./ps4-kit`](docs/sdk-llvm22.md) pour préparer le runtime, extraire les entrées OpenOrbis, qualifier Mesa, exporter et vérifier le SDK.
- [Exemple C et C++ LLVM 22](samples/hello-llvm22) et sonde EGL hors écran compilés par `./ps4-kit check "$SDK"`.
- En-tête public `<ps4-kit/window.h>` pour la fenêtre native. L’ancien chemin reste disponible.

### Corrections et migration

- L’export et la qualification Mesa fonctionnent sans dépôt Kodi. La sonde intégrée peut être remplacée avec `--probe`.
- Les tests des sources ABI, TLS, graphiques et du fournisseur aléatoire propres à Kodi passent dans le dépôt du port.
- Les exports existants restent vérifiables. Pour obtenir le nouvel en-tête, produire un nouvel export.

## 0.1.0-alpha.1 · 19 décembre 2026

[Préversion en sources](https://github.com/Nabouna32/ps4-kit/releases/tag/v0.1.0-alpha.1) · [Différences avec la base amont](https://github.com/Nabouna32/ps4-kit/compare/9c4db0d987978a6f8220df19c1b2b7f4ca25ffb1...v0.1.0-alpha.1)

### Kit commun

| Changement | Portée |
|---|---|
| [Sélection de Clang](https://github.com/Nabouna32/ps4-kit/pull/3) | CMake et le shell utilisent le même `CLANG_VER`. Les versions contradictoires sont refusées. LLVM 21 reste le choix par défaut. |
| [Erreurs de fin de thread](https://github.com/Nabouna32/ps4-kit/pull/5) | Le runtime signale les échecs d’enregistrement des destructeurs C++. |
| [Nettoyage des objets locaux au thread](https://github.com/Nabouna32/ps4-kit/pull/30) | Les objets créés pendant la destruction d’autres objets sont traités avant les plus anciens. |
| [Espace disque](https://github.com/Nabouna32/ps4-kit/pull/41) | Les fonctions existantes `statvfs` et `fstatvfs` peuvent être intégrées séparément des adaptations de chemins. |
| [Tests sur hôte](https://github.com/Nabouna32/ps4-kit/pull/45) | `bash toolchain/check-runtime.sh` vérifie les fins de thread et les mesures de stockage sans console. |

### Profil facultatif LLVM 22

Ce profil a été testé avec Kodi. Les autres applications peuvent garder leur configuration actuelle.

- [Export dédié](https://github.com/Nabouna32/ps4-kit/pull/21) avec [contrôles de compatibilité](https://github.com/Nabouna32/ps4-kit/pull/39) de la structure `stat`, de libunwind et des fonctions de génération aléatoire.
- [Exceptions C++](https://github.com/Nabouna32/ps4-kit/pull/25) avec les tables DWARF du profil statique LLVM 22.
- [Reconstruction de cinq objets](https://github.com/Nabouna32/ps4-kit/pull/41) et [reprise après échec](https://github.com/Nabouna32/ps4-kit/pull/47) sans laisser une sortie partielle.
- [Intégration graphique](https://github.com/Nabouna32/ps4-kit/pull/19) reliant EGL et Mesa à VideoOut dans le parcours de référence.

### Validation

Les tests hôtes ont été exécutés depuis l’archive publiée. Avec un export LLVM 22 préparé, deux compilations locales ont produit les mêmes cinq objets. Le [contrôle Videodec](https://github.com/Nabouna32/ps4-kit/pull/37) vérifie uniquement les signatures et la disposition des structures hors ligne. La lecture accélérée sur PS4 reste à développer et à tester.
