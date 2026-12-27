# 🎬 Qualifier la lecture vidéo sur PS4

> Version : 1.1 | Dernière mise à jour : 2026-12-27 19:55 (Europe/Paris)

## 📌 Résumé

Progresser de l’AVC matériel vers la lecture longue, puis comparer les codecs et les voies logicielles. Mesurer séparément le décodage, la conversion et la présentation. Le suivi opérationnel reste dans [#93](https://github.com/Nabouna32/PS4-Kit/issues/93) et [#188](https://github.com/Nabouna32/PS4-Kit/issues/188).

## 🧭 Ordre de qualification

1. **AVC 720p puis 1080p**. Commencer par un témoin déterministe puis augmenter la complexité, les mouvements, les références et la durée. Vérifier le recadrage des lignes de remplissage, les PTS et la restitution après copie. Comparer les tailles de pool avant de fixer un minimum.
2. **Lecture interactive**. Vérifier le drain en fin de flux, la recherche temporelle avec reprise sur image de référence et le changement de flux ou de résolution. Détecter les anciennes images après réinitialisation. Mesurer synchronisation audio/vidéo et pertes au niveau du lecteur.
3. **API commune**. Stabiliser le contrat sur le format, la capacité, les pas, les alignements, la synchronisation, la propriété et les erreurs. Garder la copie NV12 tant que la fin de lecture par le GPU et la restitution sans copie ne sont pas prouvées.
4. **4K et codecs supplémentaires**. Distinguer une source 3840 × 2160, sa réduction vers 1080p et la sortie UHD réelle sur Pro. Une réduction après décodage laisse le coût de décodage intégral. Relever le modèle de console. Ne pas généraliser un résultat Pro aux autres PS4.

## 🧪 Voies à comparer

| Flux | Première voie | Limite à vérifier |
|---|---|---|
| H.264 / AVC | Videodec2, sortie NV12 | Profil, niveau, résolution, références et cadence |
| H.265 / HEVC | Décodeur FFmpeg, 8 et 10 bits | Disponibilité effective d’une interface matérielle et coût CPU |
| AV1 | [dav1d logiciel](#-dav1d-statique-155) et FFmpeg | Coût CPU, profondeur et intérêt d’une assistance GPU |
| VP9 | Comparer FFmpeg et libvpx | Débit, profil et mémoire |
| MPEG-2 | FFmpeg | Entrelacement et coût de conversion |

Sony documente la [lecture de certains MP4 4K sur PS4 Pro](https://blog.fr.playstation.com/?p=71365) et les [profils acceptés par le lecteur système](https://www.playstation.com/fr-be/support/hardware/play-video-music-discs-usb-drives/). Cela ne garantit pas les mêmes capacités dans Videodec2. Aucune accélération HEVC ou AV1 accessible au Kit n’est établie ici.

[FFmpeg expose libdav1d](https://ffmpeg.org/ffmpeg-codecs.html#libdav1d). [Netflix et YouTube ont étudié le décodage AV1 assisté par GPU sur consoles](https://netflixtechblog.com/bringing-av1-streaming-to-netflix-members-tvs-b7fc88e42320). Avant tout portage, vérifier licences, disponibilité des interfaces, coût des transferts et gain mesuré face au CPU.

## 📐 Protocole de mesure

- Fixer les versions, empreintes, modèle, résolution visible et codée, profil, profondeur, débit du fichier, cadence et durée. Tester 24/25/30 puis 50/60 images/s selon la cible.
- Comparer à une référence logicielle. Relever les erreurs de pixels par plan, pertes, doublons, ordre des PTS, temps par image et dépassements du budget. À 25 images/s, le budget est de 40 ms.
- Séparer débit maximal hors affichage, cadence présentée et synchronisation réelle. Relever les coûts du décodeur, du drain, des copies et des conversions. Mesurer mémoire réservée, pic réellement observé et dérive sur la durée séparément.
- Sur CPU Jaguar, vérifier les instructions réellement disponibles et les chemins SIMD compilés. Comparer assembleur, nombre de threads et parallélisme par image ou par tuile. Réserver du temps au son, au rendu et au système.
- Tester la conversion couleur et la mise à l’échelle GPU en conservant une référence CPU. Distinguer NV12 et [P010](nv12.md), profondeur 10 bits et chaîne HDR effective. Vérifier plage, matrice et transfert avant de conclure.
- Conserver les échecs et indiquer les limites par modèle. Aucune promesse de temps réel sur la seule réussite d’une compilation.

## 🤝 Répartition

PS4 Kit fournit les primitives Orbis, les fournisseurs génériques facultatifs, les sondes et les mesures de capacité. Les intégrateurs choisissent les bibliothèques et les réglages du lecteur. Toute remontée doit préciser les conditions de l’essai et distinguer le résultat du Kit de celui du lecteur.


## 🎞️ dav1d statique 1.5.5

Le [fournisseur dav1d](../toolchain/build-dav1d.sh) AV1 logiciel générique ([VideoLAN 1.5.5](https://download.videolan.org/videolan/dav1d/1.5.5/dav1d-1.5.5.tar.xz), 17 novembre 2026) compile les profondeurs 8 et 16 bits (8/10/12 possibles selon flux), ASM x86-64 et sélection dynamique CPU. Archive officielle SHA-256 concordante avec le fichier publié, signature vérifiée (empreinte 65F7C6B4206BD057A7EB73787180713BE58D1ADC, clé VideoLAN publiée), notice BSD-2-Clause conservée. Aucun outil tiers/CLI distribué. Pas d'ISA AVX2/AVX512 forcée : les variantes sont compilées et choisies par le CPUID/XGETBV amont. Le profil cible utilise les pilotes LLVM 22 du Kit avec le socle Jaguar. Conserver les vérifications réelles du CPU ; le test hôte masque des capacités, il ne simule pas une console.

### 📦 Préfixe et consommation

Préparer Bash, Meson 1.10.1, NASM 3.01, Ninja, LLVM 22, pkg-config et l'archive verrouillée. Construire chaque profil dans un répertoire neuf et séparer les préfixes versionnés du SDK actif.

```bash
./toolchain/build-dav1d.sh "$MODE" "$SDK" "$DAV1D_ARCHIVE" "$OUTPUT"
./toolchain/test-dav1d.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs dav1d
```

```cmake
find_package(dav1d 1.5.5 EXACT CONFIG REQUIRED
             PATHS "${DAV1D_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE dav1d::dav1d)
```

Le préfixe fournit libdav1d.a, en-têtes/version (API 7.0.0), configuration CMake profilée, pkg-config relatif (normalisé depuis libdata/pkgconfig sur FreeBSD), notice et manifestes source/profil/contrat de build. Threads et math dans la fermeture CMake ; conserver les archives et notices requises, pas de fournisseur hôte implicite.

### 🧪 Qualification

Sur WSL le 27 décembre 2026 : hôte/Debug/Release construits avec SDK b72030c (LLVM 22.1.2) et ASM contrôlée. [Adaptation Orbis](../toolchain/dav1d-1.5.5-orbis-affinity.patch) : le triplet FreeBSD ne remplace pas le typedef cpu_set_t de la libc Kit par cpuset_t. Audit du SDK b72030c : libc.a(affinity.lo), pthread_getaffinity_np retourne -1, errno ENOSYS, pas de masque d'affinité valide. L'amont contrôle le code de retour avant CPU_COUNT et journalise l'impossibilité ; mode par défaut un thread (n_threads=0). Pour profiter du multithreading en cible, le consommateur doit choisir explicitement n_threads selon les ressources CPU autorisées et mesurer réellement. Aucun nombre magique ni affinité simulée.

Le [témoin](../toolchain/test-dav1d.c) décode deux [mires AV1 synthétiques](../toolchain/test-dav1d-fixtures.h), 3 images de 32×24, 8/10 bits, générées avec FFmpeg 7.0.2 testsrc2/libaom-av1. Références libaom et libdav1d hôte préexistant identiques ; codes de retour et dimensions contrôlés, plans visibles sans padding, 2 threads explicites et trois masques CPU (C pur, SSE2/SSSE3/SSE4.1 seulement, détection native). Trois exécutions C/C++/CMake du candidat hôte : 18 sorties YUV et SHA-256 exacts (8 bits 86b9d9a3c2e079dc8aba5e7f163dcf2ade0a1293769ceb4778bf5e4c063cb1a9, 3456 octets ; 10 bits 5ded9121b7885caa2e13e9d44b1cfdbc566eba5cb6410573cb43b254701ca7bf, 6912 octets). Environ 10 ms pour un témoin 6 décodages minuscules sur hôte (avec sorties); pas un benchmark ni une mesure Jaguar. Six OELF C/C++/CMake Debug/Release, puis six depuis préfixes relocalisés : conformes. Aucun test PS4 réel, débit 720p/1080p/4K et performance/thermique Jaguar inconnus ; voir [grille permanente](a-tester.md), #188 et intégration FFmpeg #367.
