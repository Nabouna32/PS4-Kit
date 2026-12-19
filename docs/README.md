# Documentation PS4 Kit

> Version : 1.1 | Dernière mise à jour : 2026-12-18 13:52 (Europe/Paris)

## 📌 Choisir un guide

| Sujet | Document | Contenu |
|---|---|---|
| Premiers pas | [Intégration](integration.md) | Prérequis, construction et API CMake |
| Contrat SDK Kodi | [kodi-sdk.md](kodi-sdk.md) | Export et consommation du SDK candidat LLVM 22 |
| Présentation | [kodi-videoout.md](kodi-videoout.md) | Presenter VideoOut, swapchain et propriété des buffers |
| Mesa natif | [kodi-mesa-native.md](kodi-mesa-native.md) | EGL/GLES et présentation native sur PS4 |
| Mesa hors écran | [kodi-mesa-offscreen.md](kodi-mesa-offscreen.md) | Qualification hors écran, distincte de l'affichage natif |
| Performances GPU | [gpu-thread-performance.md](gpu-thread-performance.md) | Coût CPU du thread de rendu, mesures et pistes non mesurées |
| Portages ReXGlue | [rexglue-ports.md](rexglue-ports.md) | Retours d'expérience de portages de jeux Xbox 360 |
| Historique des fusions | [archive/merge-notes/](archive/merge-notes/) | Provenance, arbitrages, paramètres et limites des intégrations historiques |
| Preuves machine | [evidence/](evidence/) | Résultats JSON conservés tels quels et référencés par les guides |

## 🧭 Règle de lecture

Les documents `kodi-*` décrivent les contrats et qualifications utiles à l'intégration Kodi. Les mesures de performance et retours ReXGlue sont des références générales, pas des garanties de performance pour Kodi. Les notes de fusion sont historiques : elles expliquent les choix et la provenance, mais ne remplacent pas les guides canoniques actuels.

Les fichiers JSON de `evidence/` sont des données de preuve. Ne pas les traduire ni les modifier à la main. Distinguer une compilation réussie, une liaison, un rendu hors écran, une présentation sur VideoOut et une validation sur console réelle.