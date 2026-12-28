# 📚 Documentation PS4 Kit

> Version : 1.31 | Dernière mise à jour : 2026-12-28 20:26 (Europe/Paris)

[Accueil](../README.md) · [Changements](../CHANGELOG.md) · [Préparation de la préversion](https://github.com/Nabouna32/PS4-Kit/issues/149) · [À tester](a-tester.md)

Commencez par compiler une application avec PS4 Kit. Ajoutez la couche graphique uniquement si vous avez besoin de rendu.

## 📊 État actuel du Kit

**Préversion en sources, SDK binaire non publié.** Le socle LLVM 22.1.2/OpenOrbis 0.5.4 repose sur l'export immuable de référence **1bec123**, avec zlib 1.4 unique, 2926 fichiers et deux modes d'une même ABI. Les limites wchar_t du compilateur et les en-têtes sont alignés. Certains fournisseurs historiques ont une compatibilité bornée par les [preuves de chaînes de SDK](sdk-llvm22.md#-compatibilité-bornée-du-correctif-wchar), sans les rebaptiser ni modifier leurs manifestes. Le sysroot et les fournisseurs facultatifs restent distincts : une application sélectionne et verrouille les paquets exacts nécessaires, puis qualifie sa propre intégration.

| Domaine | Disponible et qualifié hors console | Limites et guides |
|---|---|---|
| Socle et outils | Runtime C/C++, fils d'exécution, fichiers, compilateurs, CMake, Mesa/EGL/VideoOut | [Export et intégration](sdk-llvm22.md), [capacités natives](capacites-orbis.md) ; l'exécution matérielle reste distincte. |
| Vidéo | FFmpeg générique (profil local, profils historiques distincts), dav1d AV1 logiciel et surfaces vidéo | [Codecs et limites](video-codecs.md) ; pas de décodage matériel généralisé ni de performance console déclarés. |
| Audio | Primitives audio, fournisseurs Ogg/Vorbis/Opus/Opusfile local/FLAC C-C++ et SDL2_mixer | [Audio](audio.md), [pile Xiph](integration.md#-audio-xiph-statique-hdr) ; encode/décode hôte sur signal original, liaisons D/R, pas de rendu audio réel. |
| Images et typographie | SDL2_image, PNG/JPEG/WebP/TIFF riche, AVIF et RAW/DNG (fournisseurs), transformations ICC ; FreeType/HarfBuzz/Fontconfig riches, FriBidi/libunibreak/libass | [Images](images.md), [fournisseurs](sdk-llvm22.md) ; codecs raster et rendu texte qualifiés hors console, limites par profil. |
| Métadonnées | TagLib audio et Exiv2 riche EXIF/XMP/vidéo | [Fournisseurs](sdk-llvm22.md) ; propriétés et métadonnées sur mires originales, ne démontrent pas le décodage multimédia. |
| Disques et médias | ISO/UDF (libcdio, libudfread), DVDRead/DVDNav et filesystem virtuel, libbluray | [Lecteurs et preuves](video-codecs.md) ; lecture DVD-Video/BDMV synthétique hors console, ni lecteur physique ni menus BD-J qualifiés. |
| Réseau | TLS OpenSSL/GnuTLS, libmicrohttpd HTTPS, HTTP/2, SMB2/3, curl moderne, RTMP/RTMPS, libssh client | [Contrats réseau](network-contract.md) ; modes et protocoles positivement vérifiés précisés (libssh : liaison/PKI, pas transfert réel), aucun service par défaut ; NFS reste non promu. |
| Données et compression | SQLite VFS, XML/XSLT, JSON/plist, DOM XML, formats structurés, archives, compression zlib/XZ/BZip2/Brotli/Zstd/LZ4/LZO/libdeflate | [Fournisseurs](sdk-llvm22.md) ; formats et dépendances par profil, fermeture vérifiée, versions exactes dans les guides. |
| Bibliothèques C++ | fmt/spdlog, bibliothèques de chaînes/Unicode, PCRE2 et FlatBuffers | [Fournisseurs](sdk-llvm22.md) ; JIT et sinks réseau non qualifiés désactivés, génération de schémas avec outil correspondant. |
| Python | CPython statique, libffi pour les appels, bibliothèque standard et dépendances, ZIP cinq formats | [Fournisseurs](sdk-llvm22.md) ; extensions natives dynamiques et closures non exposées, contrat runtime [#357](https://github.com/Nabouna32/PS4-Kit/issues/357) à qualifier. |

**Comment lire cet état :** « qualifié hors console » indique les preuves hôtes et/ou liaisons Orbis D/R documentées pour chaque fournisseur ; ce n'est pas une garantie de fonctionnement sur PS4. Les [changements](../CHANGELOG.md) et les guides spécialisés donnent les versions et recettes exactes, la [grille permanente](a-tester.md) conserve les essais matériels à réaliser et leurs résultats. Ne pas dupliquer ces inventaires dans les descriptions générales.

**Priorités ouvertes :** [contrat descripteurs/socket Python](https://github.com/Nabouna32/PS4-Kit/issues/357), [limites SMB/NFS](https://github.com/Nabouna32/PS4-Kit/issues/301), [compléter les capacités optiques](https://github.com/Nabouna32/PS4-Kit/issues/368), [interfaces protégées officiellement accessibles](https://github.com/Nabouna32/PS4-Kit/issues/335), [couverture OpenOrbis](https://github.com/Nabouna32/PS4-Kit/issues/282) et [préparation de la préversion](https://github.com/Nabouna32/PS4-Kit/issues/149). La [future mise à niveau LLVM](https://github.com/Nabouna32/PS4-Kit/issues/294) reste une évaluation, pas une substitution du socle actuel. Aucune utilisation de LibJbc : [mécanisme optionnel retiré des nouveaux exports](https://github.com/Nabouna32/PS4-Kit/pull/400). Aucun contournement de protection.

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

