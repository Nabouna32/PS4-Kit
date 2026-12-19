# PS4 Kit — Journal des changements

[Accueil](README.md) · [Guide d’intégration](docs/integration.md)

## 0.1.0-alpha.1 · 19 décembre 2026

[Préversion publique en sources](https://github.com/Nabouna32/ps4-kit/releases/tag/v0.1.0-alpha.1) · [Révision a543259](https://github.com/Nabouna32/ps4-kit/tree/a543259baa0968f8d4b6426d1c3920efc747089e)

### Intégration dans une application

| Changement | Effet |
|---|---|
| [Export LLVM 22](https://github.com/Nabouna32/ps4-kit/pull/21) | Le port Kodi dispose d’un export dédié. Les autres portages conservent le profil général LLVM 21. |
| [Runtime local](https://github.com/Nabouna32/ps4-kit/pull/41) | Les développeurs peuvent reconstruire cinq objets à partir d’un export existant. Les appels statvfs sont isolés des autres fonctions de fichiers. |
| [Reprise après échec](https://github.com/Nabouna32/ps4-kit/pull/47) | Le répertoire final apparaît après validation des wrappers. Après une erreur de compilation, la même commande peut être relancée. |
| [Affichage](https://github.com/Nabouna32/ps4-kit/pull/19) | EGL et Mesa sont raccordés à la présentation VideoOut pour Kodi. |

### Correctifs du runtime

- [Destructeurs de threads](https://github.com/Nabouna32/ps4-kit/pull/30) — gestion des destructeurs qui enregistrent de nouvelles opérations pendant la fermeture.
- [Exceptions C++](https://github.com/Nabouna32/ps4-kit/pull/25) — utilisation des tables DWARF pour le déroulement de pile du profil statique LLVM 22.
- [Compatibilité système](https://github.com/Nabouna32/ps4-kit/pull/39) — vérification conjointe de la disposition de `stat`, de libunwind et des fonctions [getrandom et getentropy](https://github.com/Nabouna32/ps4-kit/pull/35).

### Tests et limites

- [x] [Commande commune avec la CI](https://github.com/Nabouna32/ps4-kit/pull/45) pour vérifier les fins de thread et les mesures d’espace disque sur hôte.
- [x] Double compilation locale des cinq objets avec un export LLVM 22 et test de reprise après échec.
- [x] Archive téléchargée depuis GitHub, empreinte vérifiée et tests hôtes exécutés après extraction.

Le [contrôle Videodec](https://github.com/Nabouna32/ps4-kit/pull/37) vérifie hors ligne les signatures et la disposition des structures. Il ne décode aucune vidéo sur console. L’archive ne fournit ni sysroot, ni bibliothèques externes précompilées, ni paquet PS4.
