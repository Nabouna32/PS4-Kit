# 📚 Documentation PS4 Kit

> Version : 1.23 | Dernière mise à jour : 2026-12-27 12:20 (Europe/Paris)

[Accueil](../README.md) · [Changements](../CHANGELOG.md) · [Préparation de la préversion](https://github.com/Nabouna32/PS4-Kit/issues/149) · [À tester](a-tester.md)

Commencez par compiler une application avec PS4 Kit. Ajoutez la couche graphique uniquement si vous avez besoin de rendu.

## 🧭 Guides par usage

| Je veux… | Lire |
|---|---|
| Choisir les interfaces natives | [Capacités Orbis et preuves](capacites-orbis.md) |
| Examiner les volumes en lecture seule | [Guide applicatif](volumes.md) |
| Mesurer les files audio | [Guide applicatif](audio.md) |
| Gérer suspension et reprise | [Guide applicatif](lifecycle.md) |
| Gérer les entrées | [Clavier, souris et Bluetooth](entrees-orbis.md) |
| Intégrer le SDK à une application | [CMake et OpenOrbis](integration.md) |
| Compiler avec PS4 Kit | [Premier exécutable](profil-llvm22.md) · [Construire un export](sdk-llvm22.md) |
| Comprendre le rendu natif ou hors écran | [EGL natif](mesa-native.md) · [Rendu hors écran](mesa-offscreen.md) |
| Utiliser la présentation sur PS4 | [VideoOut et durée de vie des images](videoout.md) |
| Qualifier les codecs et la 4K | [Parcours vidéo](video-codecs.md) |
| Travailler sur les surfaces ou les performances | [Plans NV12](nv12.md) · [Mesures GPU](gpu-thread-performance.md) |
| Retrouver l’origine d’une décision | [Retours ReXGlue](rexglue-ports.md) · [Notes historiques](archive/merge-notes/) |

## 🔍 Que vérifie chaque étape ?

| Étape | Résultat attendu |
|---|---|
| `./ps4-kit check` | Tests du runtime sur PC. |
| `./ps4-kit check /chemin/vers/export` | Contrôle supplémentaire de compilation et de lien avec cet export. |
| Sonde EGL hors écran | Vérification du chemin de rendu sans présentation à l’écran. |
| Essai sur console | Observation limitée au matériel, à la révision et au scénario exécutés. |

Les [rapports techniques](evidence/) identifient les révisions contrôlées. La création d’une sonde ne démontre pas son exécution.

- [CPU, mémoire et E/S (#224)](resource-budget.md)

- [Vérifier les contrats réseau hors console (#220)](network-contract.md)
- [Pixels, images et glyphes](images.md)
- [Simuler la saisie Unicode et la fermeture des dialogues](dialog-contract.md)
- [Simuler les transactions de sauvegarde par utilisateur](save-contract.md)


## 🧩 Composants facultatifs

- [SDL2_image 2.8.12](sdk-llvm22.md) : bibliothèque statique séparée du sysroot, avec les formats activés et les limites de dépendances documentés.
