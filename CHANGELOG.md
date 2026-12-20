# PS4 Kit — Journal des changements

## En développement

- La surface native VideoOut privilégie une mémoire en cache pour le tampon relu par le CPU.

- La vérification de l’espace disque avec `statvfs` ouvre les tubes nommés sans attendre un écrivain.

- VideoOut demande une image vide avant de retirer le dernier buffer affiché. La commande `runtime` reconstruit aussi `libps4kit-presenter.a`.

- Le profil LLVM 22 aligne le segment TLS sur 32 octets et rassemble les sections par variable. L’export SDK et la commande `runtime` fournissent le même script `link.x`.

## 0.1.0-alpha.3 · 19 décembre 2026

**Préversion en sources pour les développeurs C et C++ sur PS4.** Le profil LLVM 22 permet de compiler une application indépendante avec CMake. LLVM 21 reste le choix par défaut.

[Différences depuis le fork](https://github.com/Nabouna32/ps4-kit/compare/9c4db0d987978a6f8220df19c1b2b7f4ca25ffb1...v0.1.0-alpha.3) · [Guide LLVM 22](https://github.com/Nabouna32/ps4-kit/blob/v0.1.0-alpha.3/docs/profil-llvm22.md) · [Licence](https://github.com/Nabouna32/ps4-kit/blob/v0.1.0-alpha.3/LICENSE)

### Nouveautés et migration

- Le profil LLVM 22 utilise le nom `orbis-llvm22-native`, le vérificateur `bin/verify-orbis-sdk.py` et l’en-tête unique `<ps4-kit/window.h>`.
- Les options Mesa sont `ps4-orbis-offscreen` et `ps4-orbis-videoout`. La plateforme EGL se nomme `orbis-videoout`.
- Recréer les répertoires de compilation et les exports avant de relier les applications.

### Vérifications

Les deux variantes du profil natif ont été compilées et liées avec 19 archives Mesa chacune. Les 37 scénarios de présentation avec pilote simulé passent pour chaque variante. Sept programmes de test vérifient la consommation de chaque export avec CMake.

### Outils de développement

- Une commande unique, `./ps4-kit`, regroupe la préparation, la construction du runtime, l’extraction des fichiers OpenOrbis, la qualification Mesa, l’export et les vérifications.
- La commande `./ps4-kit export` construit un SDK autonome à partir du runtime, des fichiers OpenOrbis et des bibliothèques Mesa qualifiées.
- Un [exemple C/C++](https://github.com/Nabouna32/ps4-kit/tree/v0.1.0-alpha.3/samples/hello-llvm22) et une sonde EGL hors écran permettent de vérifier la compilation et la liaison. L’option `--probe` accepte une autre sonde.

### Bilan du fork depuis iHaiDeeZ/ps4-kit

La comparaison part de [9c4db0d](https://github.com/iHaiDeeZ/ps4-kit/commit/9c4db0d987978a6f8220df19c1b2b7f4ca25ffb1). Le runtime de base, le réseau, les fonctions de stockage et le générateur aléatoire existaient déjà en amont.

| Domaine | Ajouts et corrections du fork |
|---|---|
| Compilation | [Sélection cohérente de Clang](https://github.com/Nabouna32/ps4-kit/pull/3) entre CMake et l’environnement. Profil LLVM 22.1.2 avec libc++, libc++abi, libunwind et `wchar_t` sur 16 bits. |
| Distribution du SDK | [Export déplaçable](https://github.com/Nabouna32/ps4-kit/pull/21) avec configuration CMake, métadonnées pkg-config, manifeste et vérification des empreintes. Correction du contrôle des chemins après déplacement. |
| C++ | Correction de la liaison de [std::chrono](https://github.com/Nabouna32/ps4-kit/pull/23) sans dépendance à librt. Utilisation des [tables DWARF](https://github.com/Nabouna32/ps4-kit/pull/25) pour les exceptions avec les bibliothèques statiques. |
| Fin de thread | Les erreurs d’enregistrement des destructeurs sont remontées. Les [destructeurs enregistrés pendant le nettoyage](https://github.com/Nabouna32/ps4-kit/pull/30) passent avant les plus anciens. |
| Stockage | [Séparation de statvfs et fstatvfs](https://github.com/Nabouna32/ps4-kit/pull/41) des adaptations de chemins. Contrôle en C et C++ de la structure Orbis `stat` de 120 octets avec `st_size` à l’octet 72. |
| Fonctions aléatoires | [Intégration de getentropy et getrandom](https://github.com/Nabouna32/ps4-kit/pull/35) au cœur de l’export LLVM 22. Une application peut fournir sa propre fonction `getrandom`. |
| Graphismes | [EGL et OpenGL ES hors écran via Mesa et Zink](https://github.com/Nabouna32/ps4-kit/pull/11), puis [présentation FIFO sur VideoOut](https://github.com/Nabouna32/ps4-kit/pull/19). Tests simulés des délais, des erreurs et de la fermeture. |
| Reconstruction | Cinq objets du runtime peuvent être recompilés séparément. [Une compilation interrompue](https://github.com/Nabouna32/ps4-kit/pull/47) ne laisse plus de sortie partielle à réutiliser. |
| Vérifications | Tests sur hôte et en CI pour les fins de thread et l’espace disque. Contrôles de liaison du démarrage, de la sortie du processus et des imports ELF. |

### Limites de cette préversion

L’archive contient les sources du kit. Les bibliothèques tierces précompilées, le sysroot et les paquets PS4 sont à fournir ou à construire séparément. Les tests graphiques sur hôte ne valident pas le rendu sur console. Le [contrôle Videodec AVC](https://github.com/Nabouna32/ps4-kit/pull/37) vérifie les structures et signatures hors ligne. Le décodage matériel reste à implémenter.
