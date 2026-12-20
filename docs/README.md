# Documentation PS4 Kit

> Version : 1.6 | Dernière mise à jour : 2026-12-20 06:35 (Europe/Paris)

## 📌 Choisir un guide

| Sujet | Document | Contenu |
|---|---|---|
| Premiers pas | [Intégration](integration.md) | Prérequis, construction et API CMake |
| Profil facultatif | [LLVM 22](profil-llvm22.md) · [Contrat](sdk-llvm22.md) | Compilation C/C++, export et vérification |
| Présentation | [VideoOut](videoout.md) | Presenter VideoOut, swapchain et propriété des buffers |
| Surfaces vidéo | [Prototype NV12](nv12.md) | Géométrie et copie vérifiées sur hôte ; prototype non exporté |
| Mesa natif | [EGL natif](mesa-native.md) | EGL/GLES et présentation native sur PS4 |
| Mesa hors écran | [Rendu hors écran](mesa-offscreen.md) | Qualification hors écran, distincte de l'affichage natif |
| Performances GPU | [gpu-thread-performance.md](gpu-thread-performance.md) | Coût CPU du thread de rendu, mesures et pistes non mesurées |
| Portages ReXGlue | [rexglue-ports.md](rexglue-ports.md) | Retours d'expérience de portages de jeux Xbox 360 |
| Historique des fusions | [archive/merge-notes/](archive/merge-notes/) | Provenance, arbitrages, paramètres et limites des intégrations historiques |
| Preuves machine | [evidence/](evidence/) | Résultats JSON conservés tels quels et référencés par les guides |

## 🧭 Règle de lecture


Les fichiers JSON de `evidence/` sont des données de preuve. Ne pas les traduire ni les modifier à la main. Distinguer une compilation réussie, une liaison, un rendu hors écran, une présentation sur VideoOut et une validation sur console réelle.
Une bibliothèque liée par un consommateur n’entre pas pour autant dans les exports du SDK.
