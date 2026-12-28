# 📚 Documentation PS4 Kit

> Version : 1.29 | Dernière mise à jour : 2026-12-28 02:14 (Europe/Paris)

[Accueil](../README.md) · [Changements](../CHANGELOG.md) · [Préparation de la préversion](https://github.com/Nabouna32/PS4-Kit/issues/149) · [À tester](a-tester.md)

Commencez par compiler une application avec PS4 Kit. Ajoutez la couche graphique uniquement si vous avez besoin de rendu.

## 📊 État actuel du Kit

**Préversion en sources, non publiée sous forme de SDK binaire.** Le socle LLVM 22.1.2/OpenOrbis 0.5.4 repose sur un export immuable, contrôlé par manifeste, et deux modes de compilation d'une même ABI. Les composants facultatifs ci-dessous sont des fournisseurs séparés du sysroot, reproductibles par leurs recettes ; leur intégration à une application exige un verrou et une qualification consommateur.

| Domaine | Disponible et qualifié hors console | Limites et guides |
|---|---|---|
| Socle et outils | Runtime C/C++, fils d'exécution, fichiers, compilateurs, CMake, Mesa/EGL/VideoOut | [Export et intégration](sdk-llvm22.md), [capacités natives](capacites-orbis.md) ; l'exécution matérielle reste distincte. |
| Vidéo et audio | FFmpeg (profils LGPL/GPL), dav1d AV1 logiciel, primitives audio et surfaces vidéo | [Codecs et limites](video-codecs.md), [audio](audio.md) ; pas de décodage matériel généralisé déclaré. |
| Images et textes | SDL2_image, PNG/JPEG/WebP, FreeType et Fontconfig statiques | [Images](images.md), [fournisseurs](sdk-llvm22.md) ; profil riche final FreeType/HarfBuzz/Fontconfig qualifié hôte et liaison D/R, console ⚪. |
| Disques et médias | ISO/UDF (libcdio, libudfread), DVDRead/DVDNav, callbacks filesystem virtuel, libbluray sur fournisseurs Kit | [Lecteurs et preuves](video-codecs.md) ; lecture DVD-Video/BDMV synthétique hors console, ni lecteur physique ni menus BD-J qualifiés. |
| Réseau | TLS OpenSSL/GnuTLS, libmicrohttpd HTTPS, HTTP/2, SMB2/3, curl moderne, RTMP/RTMPS, libssh client (liaison/PKI) | [Contrats réseau](network-contract.md) ; modes et protocoles testés précisés, pas de service actif par défaut. NFS générique reste à qualifier. |
| Données et compression | SQLite, Expat, libxml2, libxslt, XZ, BZip2, Brotli, Zstd | [Fournisseurs](sdk-llvm22.md) ; zlib 1.4 du nouveau SDK qualifiée en construction/liaison, aucun export actif remplacé. |
| Python | CPython statique, libffi pour les appels, bibliothèque standard et dépendances | [Fournisseurs](sdk-llvm22.md) ; extensions natives dynamiques et closures non exposées, contrat runtime [#357](https://github.com/Nabouna32/PS4-Kit/issues/357) à qualifier. |

**Comment lire cet état :** « qualifié hors console » indique les preuves hôtes et/ou liaisons Orbis D/R documentées pour chaque fournisseur ; ce n'est pas une garantie de fonctionnement sur PS4. Les [changements](../CHANGELOG.md) et les guides spécialisés donnent les versions et recettes exactes, la [grille permanente](a-tester.md) conserve les essais matériels à réaliser et leurs résultats. Ne pas dupliquer ces inventaires dans les descriptions générales.

**Priorités ouvertes :** migration des fournisseurs vers le SDK zlib 1.4 (voir le [guide](sdk-llvm22.md#-zlib-14--fournisseur-unique-du-sdk)), [fermeture typographique complète](https://github.com/Nabouna32/PS4-Kit/issues/389), [compléter les capacités optiques](https://github.com/Nabouna32/PS4-Kit/issues/368), [interfaces protégées officiellement accessibles](https://github.com/Nabouna32/PS4-Kit/issues/335) et [préparation de la préversion](https://github.com/Nabouna32/PS4-Kit/issues/149). Aucune utilisation de LibJbc : [mécanisme optionnel retiré des nouveaux exports](https://github.com/Nabouna32/PS4-Kit/pull/400). Aucun contournement de protection.

Mettre à jour cette vue lorsque l'état d'un domaine change ; conserver les résultats, paramètres et versions détaillés dans le guide canonique concerné.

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

