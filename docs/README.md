# 📚 Documentation PS4 Kit

> Version : 1.33 | Dernière mise à jour : 2026-12-29 00:12 (Europe/Paris)

[Accueil](../README.md) · [Changements](../CHANGELOG.md) · [Préparation de la préversion](https://github.com/Nabouna32/PS4-Kit/issues/149) · [À tester](a-tester.md)

Commencez par compiler une application avec PS4 Kit. Ajoutez la couche graphique uniquement si vous avez besoin de rendu.

## 📊 État actuel du Kit

**Préversion en sources, SDK binaire non publié.** Le dernier export local consommé par Kodi est **c9cef58** (LLVM 22.1.2 / OpenOrbis 0.5.4, zlib 1.4, 2927 fichiers). Il ajoute uniquement l’en-tête de session AVC à l’export historique **1bec123** (2926 fichiers inchangés). Les deux modes Debug/Release conservent une seule ABI, runtime, outils et Mesa identiques. Les limites wchar_t du compilateur et les en-têtes restent alignés. [Preuves et manifestes de l’export](sdk-llvm22.md#-export-additif-session-avc-et-compatibilité-bornée) · [Compatibilité historique](sdk-llvm22.md#-compatibilité-bornée-du-correctif-wchar). Les paquets facultatifs restent distincts du sysroot : seuls les manifestes et combinaisons explicitement attestés peuvent être consommés ; les autres demandent une nouvelle qualification. Aucun SDK binaire distribué ni résultat matériel déduit des tests PC.

| Domaine | Disponible et qualifié hors console | Limites et guides |
|---|---|---|
| Socle et outils | Runtime C/C++, fils d'exécution, fichiers, compilateurs, CMake, Mesa/EGL/VideoOut et session AVC optionnelle | [Export et intégration](sdk-llvm22.md), [capacités natives](capacites-orbis.md), [session AVC](videodec2.md) ; l'exécution matérielle reste distincte. |
| Vidéo | FFmpeg 9.1 local et profil riche LGPL3, encodeurs/décodeurs VP8/VP9 (libvpx) et AV1 (libaom), décodage AV1 logiciel dav1d, surfaces vidéo | [Codecs et limites](video-codecs.md) ; qualifier chaque profil et SDK exact, pas d’accélération généralisée ni de performance console déclarées. |
| Audio | Primitives audio, fournisseurs Ogg/Vorbis/Opus/Opusfile local/FLAC C-C++ et SDL2_mixer, libopusenc, SoXR, SpeexDSP, WavPack, mpg123 | [Audio](audio.md), [pile Xiph](integration.md#-audio-xiph-statique-hdr) ; encode/décode hôte sur signaux originaux, liaisons D/R, pas de rendu audio réel. |
| Images et typographie | SDL2_image, PNG/JPEG/WebP/TIFF riche, AVIF et RAW/DNG (fournisseurs), transformations ICC ; FreeType/HarfBuzz/Fontconfig riches, FriBidi/libunibreak/libass | [Images](images.md), [fournisseurs](fournisseurs.md) ; codecs raster et rendu texte qualifiés hors console, limites par profil. |
| Métadonnées | TagLib audio et Exiv2 riche EXIF/XMP/vidéo | [Fournisseurs](fournisseurs.md) ; propriétés et métadonnées sur mires originales, ne démontrent pas le décodage multimédia. |
| Disques et médias | ISO/UDF (libcdio, libudfread), DVDRead/DVDNav et filesystem virtuel, libbluray | [Lecteurs et preuves](video-codecs.md) ; lecture DVD-Video/BDMV synthétique hors console, ni lecteur physique ni menus BD-J qualifiés. |
| Réseau | TLS OpenSSL/GnuTLS, libmicrohttpd HTTPS, HTTP/2, SMB2/3, curl moderne, RTMP/RTMPS, libssh client, MariaDB Connector/C | [Contrats réseau](network-contract.md) ; SQL/TLS hôte isolé, libssh liaison/PKI sans transfert réel, aucun service par défaut ; NFS reste non promu. |
| Données et compression | SQLite VFS, XML/XSLT, JSON/plist, DOM XML, formats structurés, archives, compression zlib/XZ/BZip2/Brotli/Zstd/LZ4/LZO/libdeflate | [Fournisseurs](fournisseurs.md) ; formats et dépendances par profil, fermeture vérifiée, versions exactes dans les guides. |
| Bibliothèques C++ | fmt/spdlog, bibliothèques de chaînes/Unicode, PCRE2, FlatBuffers, GLM 1.0.3 (en-têtes) et CrossGUID (UUID v4) | [Fournisseurs](fournisseurs.md), [GLM](integration.md#-glm-103-en-c17-et-c20), [CrossGUID](fournisseurs.md#-crossguid-statique-023--uuid-v4) ; JIT et sinks réseau non qualifiés désactivés, génération de schémas avec outil correspondant. |
| Python | CPython 3.14.11 statique (nouveau paquet c9cef58, chemins PyConfig explicites et uname), libffi pour les appels, bibliothèque standard et dépendances, ZIP cinq formats | [Fournisseurs](fournisseurs.md), [CPython](fournisseurs.md#-cpython-statique-31411-338) ; extensions natives dynamiques et closures non exposées, contrat runtime [#357](https://github.com/Nabouna32/PS4-Kit/issues/357) bloque encore la promotion du runtime consommateur. |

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
| Choisir les fournisseurs facultatifs | [Catalogue par domaine](fournisseurs.md) |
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

