# Documentation PS4 Kit

> Version : 1.7 | Dernière mise à jour : 2026-12-20 10:12 (Europe/Paris)

[Accueil](../README.md) · [Changements](../CHANGELOG.md)

PS4 Kit fournit un contrat commun aux applications Orbis. Un correctif
qui ne concerne qu’une application reste dans son dépôt ; le SDK documente
les interfaces réellement partagées.

## Choisir le bon guide

| Je veux… | Lire |
|---|---|
| Intégrer le SDK à une application | [CMake et OpenOrbis](integration.md) |
| Tester le candidat LLVM 22 | [Premier exécutable](profil-llvm22.md) · [Construire un export](sdk-llvm22.md) |
| Comprendre le rendu natif ou hors écran | [EGL natif](mesa-native.md) · [Rendu hors écran](mesa-offscreen.md) |
| Utiliser la présentation sur PS4 | [VideoOut et durée de vie des images](videoout.md) |
| Travailler sur les surfaces ou les performances | [Plans NV12](nv12.md) · [Mesures GPU](gpu-thread-performance.md) |
| Retrouver l’origine d’une décision | [Retours ReXGlue](rexglue-ports.md) · [Notes historiques](archive/merge-notes/) |

## Vérifier la portée d’un résultat

| Preuve | Portée |
|---|---|
| Test hôte | Ce que le PC a exécuté : il ne valide pas le firmware. |
| Compilation et lien Orbis | Un objet, une archive ou un ELF a été produit et contrôlé. |
| Sonde graphique liée | Le chemin hors écran ou VideoOut est présent dans l’ELF, pas nécessairement exécuté. |
| Test ciblé sur PS4 | Seulement le scénario et l’artefact identifiés. |

Les [preuves machine](evidence/) conservent les résultats exacts. Ne pas
modifier leurs valeurs à la main. Le fait qu’une application lie une
bibliothèque ne suffit pas à en faire une dépendance de PS4 Kit.
