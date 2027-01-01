# 🎬 Qualifier la lecture vidéo sur PS4

> Version : 1.28 | Dernière mise à jour : 2027-01-01 06:14 (Europe/Paris)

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

🟢 **Disposition active (#762).** Les profils Orbis Debug/Release de #370
sont désormais accessibles dans `ps4-kit-dav1d/active/{debug,release}`
(32 fichiers, 9 105 412 octets logiques, manifestes exacts).
La relocalisation sous garde préserve le paquet historique 03df973,
l'ABI 7.0.0, les archives et notices. Le résolveur de preuve wchar
vérifie ces deux identités à l'identique. La source historique est
retirée le 30/12/2026 après la fusion de
[Kodi #1084](https://github.com/Nabouna32/Kodi-PS4/pull/1084) (main
`4ec4a264`, CI verte, archive active et symboles AV1 réellement liés).
Les 32 fichiers et modes étaient strictement identiques, les chemins
de configuration connus (dont FFmpeg et les métadonnées libavif)
ne référencent plus le paquet historique. Retrait sous garde volume,
workspace et recettes dav1d/FFmpeg : 9 281 536 octets alloués libérés.
Le résolveur vérifie toujours les deux manifestes et leurs contenus
après retrait. Le manifeste hôte historique reste distinct ; aucun
paquet hôte n'est présent dans cette famille actuelle, aucun profil
hôte inventé ni reconstruit.



Le [fournisseur dav1d](../toolchain/build-dav1d.sh) AV1 logiciel générique ([VideoLAN 1.5.5](https://download.videolan.org/videolan/dav1d/1.5.5/dav1d-1.5.5.tar.xz), 17 novembre 2026) compile les profondeurs 8 et 16 bits (8/10/12 possibles selon flux), ASM x86-64 et sélection dynamique CPU. Archive officielle SHA-256 concordante avec le fichier publié, signature vérifiée (empreinte 65F7C6B4206BD057A7EB73787180713BE58D1ADC, clé VideoLAN publiée), notice BSD-2-Clause conservée. Aucun outil tiers/CLI distribué. Pas d'ISA AVX2/AVX512 forcée : les variantes sont compilées et choisies par le CPUID/XGETBV amont. La qualification d'origine utilisait LLVM 22 et le socle Jaguar ; les archives 1.5.5 restent exactes dans le fournisseur relocalisé et l'export SDK actif utilise LLVM 23.1.8. Conserver les vérifications réelles du CPU ; le test hôte masque des capacités, il ne simule pas une console.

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

## 🎞️ libvpx statique 1.17.0 — VP8/VP9

Source [officielle](../toolchain/libvpx.lock.json) fixée au tag v1.17.0 et commit identique sur Google et miroir WebM ; signature GPG du tag vérifiée (clé publique WebM via keyserver, confiance locale non certifiée), archive SHA-256 exacte, LICENSE/PATENTS/AUTHORS conservés. Une plateforme Orbis explicite sélectionne objets ELF64 NASM 3.01 avec LLVM 23.1.8 (nouvelle construction), PIC, threads, dispatch SIMD amont ; AVX2/AVX512 désactivés en cible (Jaguar), nomination optionnelle des threads non qualifiée désactivée sans modifier la synchronisation. Ne pas attribuer une preuve de performance ou d'exécution cible.

```bash
toolchain/build-libvpx.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-libvpx.sh "$MODE" "$OUT"
toolchain/test-libvpx.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
```

VP8/VP9 encodeurs/décodeurs, VP9 10/12 bits, post-traitements, concealment et multithreading compilés ; seuls parcours ordinaires encodage/décodage ci-dessous qualifiés, pas de tests d'entrée malformée. Aucun CLI, WebM I/O ou outil tiers installé. PC vpx 1.17.0 `--static`, CMake vpx::vpx CONFIG EXACT, fermeture math/pthread et contrôle profil. En cible Debug garde DWARF et assertions avec -O2 : première compilation sans optimisation produisait deux warnings de pile 76936/78216 > contrôle SDK 52000 ; candidat optimisé et Release sans ce warning (526 sections debug_info en Debug, aucune en Release), aucune mesure de pile réelle. RC initial Release2 dû à fin de script interrompue après installation terminée, stage/flags vérifiés puis déplacement et contrôle final RC0 sans recompilation ; résultat d'origine conservé.

Hôte : trois trames originales 64×48 par profil codec, VP8 8 bits 298 octets et écart pixels max1 (borne12), VP9 8/10/12 bits sans perte 1422/2249/3062 octets, pixels exacts. Deux threads demandés, sortie du témoin identique en dispatch automatique et scalaire (masque restrictif 0, aucune ISA forcée). C/C++/CMake 3/3 par H/D/R relocalisé et permanent ; six OELF D/R par phase, segments et tables dynamiques, mauvais profil refusé. Aucune PS4 réelle ni substitution de FFmpeg.

Paquet permanent `ps4-kit-libvpx/e68e24c48ea59098bb430062f8ab72af2b0dfbb3/{host,debug,release}`, 22 fichiers par profil ; manifestes H `46febbce86255601d3025b68f585f10a4ffccedb613cf1df098e6b403cec099a`, D `d18feeaf940b8b7825df368019ef5ca377303a28829d6a9961ecfab1b479fe78`, R `f8fb7164e0ba1164ee057d76f8734dc89c0f3118fbbee0e89823fe17aafcc85e`. SDK1bec123 et anciens fournisseurs préservés.

🟢 01/01/2027 : nouvelles constructions H/D/R et témoins C/C++/CMake
avec SDK 2c4dab5 (manifeste 61201d72) et NASM 3.01, archive officielle
5 675 704 octets vérifiée SHA-256 073bd620, conservée une fois. Manifestes
H ba8b7b55, D 51bfd867, R 03f25301 ; origine SDK exacte D/R, absente en
hôte. Configuration VP8/VP9 et haute profondeur conservée, AVX2/AVX512
désactivés en cible ; dispatch automatique/scalaire hôte concordants.
La recette vérifie le SDK effectivement choisi avant/après construction ;
le verrou source n'impose plus l'ancien manifeste. Trois actifs inchangés,
stages temporaires supprimés. --elf-only vérifie le lien sans conversion ;
aucun test PS4.


## 🎞️ libaom statique 3.15.3 — AV1

[Fournisseur générique facultatif](../toolchain/build-libaom.sh) complémentaire de dav1d : encodeur et décodeur AV1, 8/10/12 bits, PIC, threads, détection CPU à l'exécution. [Source officielle verrouillée](../toolchain/libaom.lock.json), tag v3.15.3, commit `b141d9c45db236335351c8a4b2a14b3ade27c937`, archive SHA-256 exacte, notices LICENSE/PATENTS/AUTHORS conservées. Aucun CLI, aucun remplacement de dav1d ou FFmpeg. LLVM et NASM sélectionnés localement (fabrication historique : LLVM22, NASM3.01, SDK1bec123). Cible Jaguar sans objets AVX2/AVX512 (270 membres contre 330 hôte). Debug optimisé -O2 avec symboles ; Release distinct.

```bash
toolchain/build-libaom.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-libaom.sh "$MODE" "$OUT"
toolchain/test-libaom.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
```

Le préfixe fournit libaom.a, en-têtes, pkg-config `aom` et CMake `AOM::aom` CONFIG EXACT avec math/threads. Utiliser un préfixe explicite par mode, `PKG_CONFIG_LIBDIR` dédié et `pkg-config --static` ; CMake refuse les archives modifiées, les fournisseurs concurrents et les profils incompatibles. Les trois profils sont séparés du SDK actif.

### 🧪 Qualification

Sur WSL le 28 décembre 2026 : trois trames originales 64×48 par profondeur, 8/10/12 bits, lossless exact sur tous les pixels, deux threads demandés ; encodages 15692/12658/7359 octets sur l'hôte. Décode aussi les deux mires historiques 32×24 (8/10 bits, trois trames) : 3456/6912 octets, empreintes FNV-1a 64 bits `68c3754a85f2c925`/`8600d90b4c81c385`, comparées aux références. H/D/R C/C++/CMake 9/9 puis répétition depuis les paquets relocalisés, six OELF D/R par phase contrôlés. Quatre refus de profil CMake vérifiés. Contrôle natif du Kit RC0.

[Audit statique](../toolchain/check-libaom-stack.py) : réservations immédiates individuelles maximales Debug 98440 et Release 98520 octets, respect du seuil d'alerte 128 Kio ; aucun ajustement non immédiat sous la forme `sub rsp` observée. Ce n'est pas une borne de chaîne d'appels, de pile disponible ou de consommation réelle. Mesurer la pile, cadence, CPU, mémoire et choix de threads sur cible avant usage intensif. Aucun essai PS4 réel, aucune preuve d'accélération ou de temps réel.

Paquets permanents `ps4-kit-libaom/4209e77d9ae2ea4cfc445f9f994314ae06a15bae/{host,debug,release}`, manifestes H `4a99a4fa00806b61b5bb72eafde20dad966812eb4c8d6b7da98abf123ca668fc`, D `9f861e51aaf5483250e8aa9c53dfe4b3e2561d16bbd8a3a032fcbcfcd7f4b172`, R `17a76759594b3a7f49c819c4d07798f3bbe0c6a30ab218630447be5bb6477822`.

🟢 01/01/2027 06:30 (Europe/Paris) : nouvelles constructions H/D/R et
témoins C/C++/CMake avec le SDK 638a993 (manifeste 778804a5), NASM 3.01.
Archive officielle 6 632 070 octets, SHA-256 12c01dc731ed7b5a999e28120b45bf58a002ba3435a4ba2cfbc1e084a27c9c04.
Manifestes H 1bb11578, D f8f36de7, R e36a8dfd ; marqueur du SDK exact D/R,
absent en hôte. Source, configuration et garde de pile conservées ;
les trois fournisseurs actifs sont inchangés. Le témoin --elf-only
contrôle le lien sans conversion. Stages temporaires supprimés.
Aucun essai PS4.

### 📦 Fournisseurs actifs libvpx et libaom (#842)

Les sources et profils statiques H/D/R ci-dessus sont conservés à
l'identique. La preuve [codec-active-providers.json](../toolchain/codec-active-providers.json)
distingue l'identité historique de fabrication du SDK de **liaison du
consommateur**. Aucune réécriture du verrou d'origine ni recompilation
des bibliothèques. Les témoins C/C++/CMake 18/18 sont relus contre LLVM
23.1.8 et le SDK actif ; 12 OELF D/R contrôlés. Hôte : VP8 (écart max
1), VP9 8/10/12 bits sans perte, dispatch auto/scalaire identique ;
AV1 8/10/12 bits sans perte et références originales 8/10 bits.

Après fusion, promotion sous garde aux chemins
`ps4-kit-libvpx/active/<mode>` et `ps4-kit-libaom/active/<mode>`.
Les applications choisissent explicitement le fournisseur :

```bash
./ps4-kit info "$SDK" --provider libvpx --provider libaom --cmake-args debug
./ps4-kit info "$SDK" --provider libvpx --provider libaom --pkg-config-args debug
```

CMake : `vpx::vpx` et `AOM::aom` (cf. configurations respectives) ;
pkg-config : `vpx` et `aom`. Le témoin AOM vérifie le marqueur de fabrication des nouveaux préfixes ;
les préfixes historiques conservent leur preuve d'origine ; l'option `--qualify-consumer-sdk` exige la preuve
des octets exacts et du SDK de liaison. Les anciens chemins restent protégés
si la fermeture FFmpeg riche les référence. Aucune intégration Kodi
supplémentaire, performance, décodage matériel ou exécution PS4 revendiquée.

## 🎬 FFmpeg statique 9.1

[Fournisseur facultatif générique](../toolchain/build-ffmpeg.sh), source [FFmpeg 9.1](https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz), SHA-256 1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433, signature GPG traditionnelle FCF986EA15E6E293A5644F10B4322F04D67658D8 vérifiée avec clé officielle (signature PQ non vérifiée). Aucun CLI, aucun binaire tiers distribué ; conserver les notices, sources et adaptations correspondantes.

### 📦 Contrat du paquet

Six archives statiques : avformat 63.16.100, avcodec 63.24.100, avfilter 12.8.100, avutil 61.19.100, swscale 10.5.100, swresample 7.6.100. Choisir explicitement le profil `lgpl3` (sans composants GPL) ou `gpl3` (GPL version 3 ou ultérieure). OpenSSL 3 exige le contrat version3 ; aucun nonfree ni autodétection de fournisseurs. Respecter les obligations applicables à la redistribution des archives liées statiquement (sources correspondantes, notices et, selon profil, conformité GPL de l'ensemble ou possibilité de relier une application LGPL à une variante modifiée, y compris les conditions de débogage). Aucune publication binaire.

**Profil de base historique (27/12)** : OpenSSL 3.5.10, dav1d 1.5.5, bzip2 1.0.8, liblzma 5.8.5, zlib du SDK (1.3 ; hôte 1.3.1), iconv et pthreads du socle, LLVM 22/NASM 3.01, configuration cible x86-64 btver2 (Jaguar) et dispatch CPU. SceNet explicite seulement cible ; atomic/dl hôtes si requis. HTTP(S) natif OpenSSL compilé, libcurl transport explicitement OFF tant que #361 n'est pas entièrement qualifiée. Pas de libpostproc dans FFmpeg amont 9.x, pas de libavdevice, pas de bibliothèques externes non qualifiées (libass notamment) ni accélération matérielle présumée. Les éventuels ajouts spécifiques, profils et patches des intégrateurs restent chez eux ; aucun remplacement silencieux d'un FFmpeg consommé avec API ou fonctionnalités différentes.

```bash
./toolchain/build-ffmpeg.sh "$MODE" "$LICENSE_PROFILE" "$SDK" "$FFMPEG_ARCHIVE" \
    "$OPENSSL_PREFIX" "$DAV1D_PREFIX" "$BZIP2_PREFIX" "$XZ_PREFIX" "$OUTPUT"
./toolchain/test-ffmpeg.sh "$MODE" "$LICENSE_PROFILE" "$SDK" "$OUTPUT/prefix" \
    "$OPENSSL_PREFIX" "$DAV1D_PREFIX" "$BZIP2_PREFIX" "$XZ_PREFIX" "$CREATE_FSELF"
```

Utiliser un dossier neuf par licence et mode. Les manifestes verrouillent les fournisseurs (SHA-256 de leur inventaire vérifié), l'archive et l'en-tête zlib exacts, la configuration des composants et les archives finales. Ils permettent de vérifier et relocaliser les paquets sans présumer une identité binaire entre répertoires de compilation (chemins de debug/configuration). Les métadonnées pkg-config sont relatives, sans objets de démarrage ni préfixes locaux hardcodés ; toujours renseigner explicitement `PKG_CONFIG_LIBDIR` avec le paquet, ses quatre fournisseurs et le répertoire pkg-config zlib du SDK, vider PKG_CONFIG_PATH et utiliser `pkg-config --static --cflags --libs libavfilter libavformat libavcodec libswscale libswresample libavutil`. En hôte, choisir explicitement l'archive zlib (pas un .so). Pour CMake :

```cmake
set(FFMPEG_LICENSE_PROFILE gpl3) # ou lgpl3 selon le paquet réellement choisi
set(FFMPEG_OPENSSL_ROOT "${OPENSSL_PREFIX}")
set(FFMPEG_DAV1D_ROOT "${DAV1D_PREFIX}")
set(FFMPEG_BZIP2_ROOT "${BZIP2_PREFIX}")
set(FFMPEG_XZ_ROOT "${XZ_PREFIX}")
set(FFMPEG_ZLIB_LIBRARY "${SDK}/lib/libz.a")
set(FFMPEG_ZLIB_HEADER_DIR "${SDK}/include")
find_package(FFmpeg 9.1 EXACT CONFIG REQUIRED PATHS "${FFMPEG_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE FFmpeg::FFmpeg)
```

CMake refuse un profil incompatible, une licence non explicitement choisie, un manifeste différent ou une archive manquante. Contrôler aussi les inventaires complets avant déploiement.

### 🧪 Qualification et limites

[Témoins C API](../toolchain/test-ffmpeg.c), trois chemins de consommation C/C++/CMake, [mires originales](../toolchain/fixtures/ffmpeg-fixtures/README.md) dans Git, AV1 réutilisant la source canonique dav1d. H264 MP4 et VP9 WebM : trois images 64×48, YUV420p 13824 octets, SHA-256 de référence exact. PCM WAV mono 48 kHz : 4800 échantillons, SHA-256 exact. AAC : 4800 échantillons, 100 passages positifs par zéro (1 kHz), pic 5091, SHA-256 5e0a7243361ba4d4ffb17f4547245b2f18b1d6df8d318c12c975f15a8c4f1b73 pour GPL3 hôte. L'avertissement amont de timestamps pour les échantillons écartés reste visible ; la vérification n'impose pas les arrondis d'une ancienne version. AV1 libdav1d 8 et 10 bits : trois images 32×24, plans visibles sans padding, hashes exacts du témoin dav1d. SubRip : texte synthétique, PTS 1000 ms, durée 1500 ms, EOF. Les filtres/conversions sont liés et leurs contextes alloués ; pas de benchmark. HEVC compilé mais décodage non testé (ancienne référence inutilisable), ASS/SSA/WebVTT/PGS déclarés, pas de rendu de sous-titres testé.

[Adaptation des sockets](../toolchain/ffmpeg-9.1-fd-check.patch) : le helper FD du Kit contrôle effectivement non-héritage et nonblocage par lecture, modification, relecture ; création/acceptation refusées et fd neuf fermé si état non établi, échec de fermeture visible. Les chemins connect/WHIP ne continuent pas après échec du nonblocage. Le témoin hôte ouvre une socket sans connexion, ni bind, ni écoute, vérifie les drapeaux et ferme ; il énumère file/http/https/tcp mais n'établit aucune connexion. Pas de validation DNS/TLS/streaming, ni de preuve du contrat des descripteurs sur console. L'obstacle transversal #357 reste : fichier et réseau Orbis réels à qualifier avant intégration produit. Aucun test PS4 réel, débit et performance Jaguar non mesurés. Conserver les consommateurs existants jusqu'à qualification de leur profil et des adaptations nécessaires.

Résultats WSL du 27 décembre 2026 (SDK b72030c, LLVM 22.1.2) : les trois builds (hôte, Debug, Release) de chaque licence ont réussi. Hôte : licence effective contrôlée à l'exécution, trois consommations C/C++/CMake par profil, 36 décodages au total puis répétition depuis les fixtures du dépôt, mêmes résultats pour LGPLv3 et GPLv3. Douze OELF Debug/Release conformes (3 consommations × 2 modes × 2 licences), puis douze depuis les quatre préfixes relocalisés ; 198 fichiers vérifiés chacun, aucun fournisseur hôte en cible. CMake refuse également une licence incohérente. Tous les contrôles natifs du Kit ont passé. Artefacts locaux distincts du SDK actif ; aucune publication ni substitution d'une application.

### 🎛️ Profil riche LGPL3

Le profil explicite `rich` est une extension facultative de la même recette, zlib 1.4 et SDK exacts. [Verrou cible actuel](../toolchain/ffmpeg-rich-target.lock.json) (Debug/Release, Kit 8bf362e) ; [verrou hôte historique](../toolchain/ffmpeg-rich.lock.json) (SDK 1bec123, non requalifié ici) : 20 racines par mode (y compris zlib), OpenSSL/dav1d/bzip2/xz, libaom (encodeur uniquement, décodage AV1 via dav1d), libvpx VP8/VP9, Opus/Vorbis/Ogg, SoXR et libass avec sa fermeture typographique exacte. Aucun profil GPL ou nonfree ajouté. Le profil de base reste inchangé.

Créer un JSON local associant chaque clé du verrou au préfixe réel du mode (pour zlib cible : le SDK exact). Les chemins doivent être absolus, sans espace. Le résolveur refuse un SDK, un inventaire, une clé ou un fournisseur différent et vérifie chaque fichier du manifeste. Passer ce JSON en dixième argument de `build-ffmpeg.sh`, en dixième argument de `package-ffmpeg.sh`, et en onzième argument de `test-ffmpeg.sh` (dixième : dossier fixtures ou chaîne vide). Pour la consommation CMake, définir `FFMPEG_FEATURE_PROFILE=rich`, `FFMPEG_LICENSE_PROFILE=lgpl3`, toutes les racines `FFMPEG_<NOM>_ROOT` demandées par [la configuration](../toolchain/FFmpegConfig.cmake), ainsi que zlib explicite ; pour pkg-config, ajouter les répertoires relatifs de tous les fournisseurs à `PKG_CONFIG_LIBDIR`. Le lien statique utilise un groupe d'archives. Aucun fournisseur hôte implicite.

Pour une reconstruction standard du profil riche LGPL3, `ps4-kit port ffmpeg-rich --ensure --sdk <SDK standard qualifié> --archive <archive> --output <famille>/candidate --fself <outil de test cible>` prépare désormais les racines Debug/Release à partir du Kit et utilise les recettes existantes de construction et de test. Le cache ne reconstruit qu’en cas de changement d’entrées dûment identifié ; un candidat antérieur vérifié est conservé si l’opération échoue. Une reconstruction requise produit un reçu de fermeture local depuis le SDK effectif et les inventaires actifs, puis les vérifie dans la recette, l’empaquetage et les tests. Les fournisseurs réellement changés sont attestés par le résolveur Kit ; un simple changement de SHA du SDK ne bloque pas la construction. Le profil LGPL3, versions réellement compatibles et promotion vérifiée restent obligatoires. Les paquets déjà attestés gardent leur provenance et leurs archives. Commandes et refus testés sur hôte, pas de nouveau build FFmpeg cible. Avec l’export 147d36b, la fermeture réelle de 20 racines (SDK zlib compris) est vérifiée via le reçu dynamique, le fournisseur bzip2 est attesté par les arguments publics Kit, et --ensure renvoie REUSED_ACTIVE sans reconstruire FFmpeg.

**Qualification WSL du 28 décembre 2026** : H/D/R installés et 9/9 consommations C/C++/CMake, puis 9/9 depuis les préfixes relocalisés (six OELF D/R contrôlés par phase). Hôte : les sept mires historiques, silence SoXR 4410→4800 échantillons exact, cinq encodeurs sur trames originales ou silence (paquets : AV1 3, VP8 3, VP9 3, Opus 4, Vorbis 2), filtres ASS/subtitles disponibles, pas de test du rendu ASS via FFmpeg. Refus CMake d'une licence ou d'un profil implicite. La régression du profil de base LGPL3 hôte réussit avec le paquet historique. Debug : compilation terminée, commande initiale interrompue au stade installation après modification de la recette ; installation et packaging séparés RC0, tests complets réussis sans recompilation. Pas de test PS4 réel, de benchmark, de connexion réseau, d'accélération matérielle ni d'adoption par un consommateur.

Paquets historiques `ps4-kit-ffmpeg-rich/334d68b344abeb155cdbe66314b3f5befb95fa8e/{host,debug,release}`, 201 entrées SHA-256 chacun. Manifestes H `c476195c78d97eccbda172d3ee4aa4a79333c7531aba89ea0a20880ce67cac02`, D `27127b800217f74df9ee94d185692d5a59bd38e8311535839198009bb80ff4d1`, R `041888e197e6edc47abe0fb3c8deb867ca2a14d9ae34b4bb10d66f152ca02ec0`. Aucun artefact distribué, aucune modification du SDK actif.

### 🔁 Qualification cible actuelle pour VLC · #888

🟢 **Nouveau candidat 5db8c3d (01/01/2027) :** reconstruction FFmpeg riche LGPL3 des deux profils sur le SDK `5db8c3d`, via `ps4-kit port ffmpeg-rich --ensure`. Les 19 fournisseurs par profil ont été vérifiés avant fabrication ; zlib et ses en-têtes sont identiques. Les six liaisons C/C++/CMake ont réussi, les profils/configurations de composants sont identiques à la référence précédente et les inventaires complets sont attestés : Debug `0351c043998b8ef356be3129261efec1b738b5f4c6204ae55510fb87f8019e06`, Release `9d65c6402897b63b7422df541d5889620573763500910e9314883ea3852826b9`. La promotion standard et le lien VLC réel restent à réaliser ; aucun essai console.

**Référence historique 8bf362e :**

🟢 FFmpeg 9.1 riche LGPL3, SDK 8bf362e / LLVM 23.1.8, six archives par
profil cible. Les [verrous](../toolchain/ffmpeg-rich-active.lock.json)
attestent les paquets Debug/Release à l'identité de fabrication exacte.
Les 2 338 options de composants (1 846 ON) et la configuration de profil
sont **octet pour octet identiques** aux anciens paquets D/R, aucune perte
de fonctionnalité. Neuf manifestes de dépendances ont évolué ; les
fermetures polices/libass et zlib/OpenSSL actuelles concordent exactement.
L'archive officielle de 12 557 532 octets a le SHA-256 attendu ; les licences,
le mode LGPL3 et l'absence de composants nonfree/GPL sont contrôlés.

| Profil | Inventaire | Taille logique | Liaison C/C++/CMake |
|---|---:|---:|---|
| Debug | 202 fichiers | 200 839 520 octets | 3/3 |
| Release | 202 fichiers | 43 973 130 octets | 3/3 |

Six OELF inspectés, refus de licence et profil incompatibles. Les
[tests du résolveur](../toolchain/test-ffmpeg-rich-resolver.py) contrôlent
aussi SDK, manifeste, racines redirigées et inventaire inattendu.
Le [résolveur de fournisseur actif](../toolchain/ffmpeg-rich-active-provider.py)
vérifie l'inventaire FFmpeg et les 19 fournisseurs exacts, zlib du SDK,
licence, configuration, source et contrat de fermeture. Chemin stable
`ps4-kit-ffmpeg-rich/active/<mode>` après promotion contrôlée.
Aucune duplication du SDK ni changement de FFmpeg Piers 9.0.3 pour Kodi.
Les applications sélectionnent explicitement la version requise.

~~~bash
./ps4-kit info "$SDK" --provider ffmpeg-rich --cmake-args debug
./ps4-kit info "$SDK" --provider ffmpeg-rich --pkg-config-args release
~~~

Les arguments CMake comprennent la licence, le profil riche, les 19
racines et zlib ; les chemins pkg-config des dépendances sont également
attestés. Les recettes cible choisissent par défaut le verrou cible
actuel, jamais un préfixe historique. Le profil hôte historique reste
distinct ; sa fermeture actuelle doit encore être requalifiée. Aucun
nouvel essai hôte de lecture, console, PKG ou publication. L'adoption
effective VLC est suivie dans [VLC #7](https://github.com/Nabouna32/VLC-PS4/issues/7).
Le paquet précédent reste protégé tant que le consommateur référence son chemin.

## 💿 libudfread statique 1.2.0

[Fournisseur UDF](../toolchain/build-libudfread.sh) générique ([archive VideoLAN](https://download.videolan.org/pub/videolan/libudfread/1.2.0/libudfread-1.2.0.tar.xz)), lecture seule d'une image UDF autorisée, via chemin local ou callback blocs explicite. SHA-512 publiée vérifiée, SHA-256 bb477cbd4cfbfc7787d9d05b71ee5e70430f5cfebf1297497f7e83547958050f ; aucune signature publiée constatée. LGPL-2.1-or-later, notice conservée et obligations de reliaison en statique à respecter. Aucun accès au lecteur optique, aucun déchiffrement ou contournement de protection. Les applications restent responsables de leurs sources, droits et ressources.

### 📦 Préfixe et consommation

Meson 1.10.1/Ninja, LLVM 22, bibliothèque statique et API publique (SONAME amont 3.0.0, paquet 1.2.0), pthreads et pread détectés à la configuration. Les exemples CLI ne sont pas distribués. Le [correctif](../toolchain/libudfread-1.2.0-version-cxx.patch) ajoute la déclaration C manquante autour de udfread_get_version dans le header version : lien C++ amont échouait par symbole manglé, correction sans changement d'ABI C. Les valeurs d'erreur amont restent visibles.

```bash
./toolchain/build-libudfread.sh "$MODE" "$SDK" "$UDFREAD_ARCHIVE" "$OUTPUT"
./toolchain/test-libudfread.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" "$GENISOIMAGE"
# GENISOIMAGE requis seulement pour le test hôte (version 1.1.11).
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs libudfread
```

```cmake
find_package(libudfread 1.2.0 EXACT CONFIG REQUIRED
             PATHS "${UDFREAD_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE libudfread::udfread)
```

Paquet relocalisable : libudfread.a, trois en-têtes, pkg-config relatif et CMake contrôlant le profil, source/notice/patch et manifeste d'artefacts. Construire chaque mode dans un dossier neuf, hors SDK actif. Pas de fallback vers un fournisseur hôte.

### 🧪 Qualification

WSL, SDK b72030c / LLVM 22.1.2 : hôte, Debug et Release compilés. [Témoin C API](../toolchain/test-libudfread.c) et [génération d'image](../toolchain/test-libudfread.sh) exclusivement synthétiques : genisoimage 1.1.11 déjà disponible, volume PS4KIT_UDF_TEST, 437 blocs de 2048 octets (894976 octets), deux fichiers texte dont un vide, répertoire et nom UTF-8 « café.txt », charge binaire déterministe de 7003 octets. Trois consommations hôtes C/C++/CMake valident volume et taille, inventaire et rewind, openat, adresse de bloc, trois blocs exacts, lecture traversant frontière, seek/tell/EOF, texte/Unicode et refus d'un fichier inexistant. Chaque exécution lit aussi l'image via callback mémoire borné, 26 lectures et une unique fermeture ; SHA-256 de l'image inchangé avant/après. Aucune image binaire ni outil tiers ajouté au dépôt. L'empreinte d'image varie avec les métadonnées du générateur ; la comparaison de contenu est déterministe. Six OELF C/C++/CMake D/R puis six depuis préfixes relocalisés : conformité du lien, pas d'exécution cible. Pas de test PS4 réel, accès lecteur physique non établi ; voir #368 et la grille matérielle permanente.

## 📀 libdvdread statique 7.1.1

[Fournisseur générique DVD-Video](../toolchain/build-libdvdread.sh), source [VideoLAN 7.1.1](https://download.videolan.org/videolan/libdvdread/last/libdvdread-7.1.1.tar.xz), SHA-256 a0d47876548bec806774bbf8dbf20bb19ba139464383156b32eb8e59915b90a9, signature GPG 65F7C6B4206BD057A7EB73787180713BE58D1ADC vérifiée. Bibliothèque GPL-2.0-or-later (amont GPLv2/v3), conserver licences, notices, sources correspondantes et respecter GPL pour la redistribution liée statiquement. Aucun binaire publié.

### 📦 Profil explicite sans déchiffrement

L'option Meson amont libdvdcss=disabled autorisait encore le chargement dynamique. Le [correctif](../toolchain/libdvdread-7.1.1-no-css.patch) interdit la liaison, le chargement et les wrappers CSS/CPXM dans ce profil sans déchiffrement. Il supprime aussi le sondage préalable d'une entrée inconnue, la substitution d'un périphérique à un répertoire, l'inspection des montages et les chemins physiques implicites. DVDOpen et DVDOpenStream acceptent uniquement DVD-Video via image régulière explicite, répertoire ou callback fourni, VMG IFO et table de titres réellement vérifiés ; les types DVD-Audio et DVD-VR sont explicitement refusés avant I/O. Ce profil ne prétend pas faire de détection automatique. Le contrat DVDOpenFiles (système de fichiers fourni par l'application) conserve la propriété du callback en cas d'échec, mais n'a pas reçu de test fonctionnel spécifique. Aucun droit au lecteur physique ni support de contenu protégé établi. Aucun contournement.

Meson 1.10.1/Ninja, LLVM 22, bibliothèque statique (SONAME amont 8.2.0, paquet 7.1.1). En-têtes et pkg-config relatif, CMake profilé, notices et manifeste. Fermeture vérifiée : pas de dlopen/dlsym/dlclose, symboles CSS ni inspection des montages dans les archives. Le contrat FD/fichiers réel Orbis reste à qualifier (#357).

```bash
./toolchain/build-libdvdread.sh "$MODE" "$SDK" "$DVDREAD_ARCHIVE" "$OUTPUT"
./toolchain/test-libdvdread.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" \
    "$FFMPEG" "$DVDAUTHOR" "$GENISOIMAGE" # trois outils requis seulement en hôte
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs dvdread
```

```cmake
find_package(dvdread 7.1.1 EXACT CONFIG REQUIRED PATHS "${DVDREAD_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE dvdread::dvdread)
```

### 🧪 Qualification

[Témoin C API](../toolchain/test-libdvdread.c) et [génération](../toolchain/test-libdvdread.sh) : mire originale PAL 720×576 à 25 images/s, une seconde de vidéo synthétique MPEG-2 et signal 1 kHz AC3 mono 48 kHz. FFmpeg hôte 7.0.2, dvdauthor 0.7.2 (paquet officiel Ubuntu 0.7.2-3build2 amd64, SHA-256 c80200b9d8eb9bd4c31b69afd4c9c5df15feeb5fb2b5b134b0e171f406284e92, extrait isolément sans installation), genisoimage 1.1.11, aucun outil ou image ajouté à Git. Pas de contenu tiers, clé ni média utilisateur.

Sur WSL SDK b72030c/LLVM22.1.2, hôte, D/R construits RC0. Trois chemins C/C++/CMake × trois entrées (dossier, ISO, callback mémoire) : 9 exécutions réussies ; DiscID identique 904e6d5498c6fd2da183daf8e1b6fe8f, une table titre, VMG/VTS IFO et signatures exactes, 413 blocs VOB, premiers et derniers trois blocs concordants avec le VOB généré, 23 lectures et 17 seeks du callback. DVD-Audio et DVD-VR refusés explicitement. Les SHA des ISO/IFO/VOB restent inchangés avant/après chaque exécution ; pas de test sur une entrée corrompue ni lecteur réel. Les 6 OELF D/R puis 6 depuis paquet relocalisé sont conformes (24 fichiers par paquet). L'amont émet un avertissement de prototype manquant ifoFree_UD_PGCIT ; conservé et non masqué, aucun échec de compilation. Préparer libdvdnav séparément, aucune navigation interactive ni exécution console acquise.

## 🧭 libdvdnav statique 7.0.0

[Fournisseur navigation DVD-Video](../toolchain/build-libdvdnav.sh), source [VideoLAN 7.0.0](https://download.videolan.org/videolan/libdvdnav/last/libdvdnav-7.0.0.tar.xz), SHA-256 a2a18f5ad36d133c74bf9106b6445806fa253b09141a46392550394b647b221e, signature GPG 65F7C6B4206BD057A7EB73787180713BE58D1ADC vérifiée. GPL-2.0-or-later, SONAME amont 4.4.0, paquet 7.0.0. Respecter licences, sources correspondantes, notices et obligations de redistribution statique. Aucun binaire publié.

### 📦 Fournisseur unique

Consommer exclusivement libdvdread 7.1.1 Kit qualifié précédemment, profil sans déchiffrement, verrou de son manifeste et vérification des archives. Meson nofallback, pkg-config exige version exacte ; CMake exige DVDNAV_DVDREAD_ROOT et manifeste attendu. Aucun fournisseur du système ni sous-projet dupliqué. LLVM 22/Meson 1.10.1/Ninja et pthreads du socle ; aucune voie de chargement CSS/DRM.

Le [correctif](../toolchain/libdvdnav-7.0.0-stream-input.patch) conserve les callbacks déjà possédés par DVDread lorsque la VM est réinitialisée sans nouvelle source ; les handlers sans callback retournent une erreur (et non un octet fictif). Le titre/volume et le serial (encodage 8 bits uniquement) utilisent l'API UDF de l'entrée déjà validée, sans second open brut ; métadonnées indisponibles pour un dossier (message et chaînes vides, contrat API conservé). Aucun préchargement spéculatif de VOB pour déchiffrement. L'entrée reste explicite, DVD-Video seul, sans lecteur physique ni auto-détection de médias protégés.

```bash
./toolchain/build-libdvdnav.sh "$MODE" "$SDK" "$DVDNAV_ARCHIVE" "$DVDREAD_PREFIX" "$OUTPUT"
./toolchain/test-libdvdnav.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$DVDREAD_PREFIX" \
    "$CREATE_FSELF" "$FFMPEG" "$DVDAUTHOR" "$GENISOIMAGE" # outils de génération hôte uniquement
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$DVDREAD_PREFIX/lib/pkgconfig"
pkg-config --static --cflags --libs dvdnav
```

```cmake
set(DVDNAV_DVDREAD_ROOT "${DVDREAD_PREFIX}")
find_package(dvdnav 7.0.0 EXACT CONFIG REQUIRED PATHS "${DVDNAV_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE dvdnav::dvdnav)
```

### 🧪 Qualification

[Témoin C API](../toolchain/test-libdvdnav.c), [générateur commun](../toolchain/make-test-dvd-fixture.sh) avec libdvdread : DVD PAL synthétique 1 s, aucun contenu tiers. Sur WSL SDK b72030c / LLVM 22.1.2, builds hôte/D/R RC0. C/C++/CMake × dossier/ISO/callback mémoire, neuf exécutions réussies ; 1 titre/1 chapitre, événements VTS et cellule, 411 blocs de données + 2 paquets NAV dans l'ordre exact des 413 blocs VOB, STOP, reset et rejeu identiques, callback 844 lectures/13 seeks. Vérification métadonnées volume exactes sur image/flux, absence explicite sur dossier. Hashes ISO, IFO et VOB inchangés ; témoins DVDread repassés après mutualisation du générateur. Le reset amont effaçait des callbacks encore référencés : correction qualifiée sur cette navigation ordinaire. Six OELF D/R puis six depuis préfixes relocalisés (18 fichiers chacun) avec fermeture DVDread exacte. Pas de menu interactif ni navigation complexe testés, aucun décodage vidéo/audio mesuré, aucun test PS4 réel, #357 reste pour fichiers et réseau réels. Aucun remplacement consommateur sans validation d'intégration.

### 🔌 Filesystem DVD-Video explicite

Le [complément générique](../toolchain/libdvdnav-7.0.0-filesystem.patch) ajoute `dvdnav_open_files(&nav, priv, logcb, path, fs)` avec `dvd_reader_filesystem_h` de DVDRead 7.1.1. Les callbacks stat/dir/file/read/seek/close sont tous requis ; fournir la racine virtuelle choisie par l'appelant, aucun chemin natif par repli ni recherche de lecteur physique. Le profil DVD-Video non protégé reste identique ; pas de déchiffrement.

DVDRead transfère la propriété du filesystem dès l'ouverture de son lecteur, mais l'initialisation VM/IFO/cache DVDNav peut encore échouer. Un proxy retarde la fermeture du filesystem original jusqu'au succès complet de l'ouverture DVDNav. Un échec laisse la propriété à l'appelant ; un succès implique une fermeture unique par dvdnav_close. Les callbacks et leur contexte restent valides jusqu'à fermeture. Les duplications empruntent le lecteur/VMGI du propriétaire : utiliser `dvdnav_free_dup` avant `dvdnav_close` du propriétaire, sans opérations concurrentes sur le lecteur partagé. Les erreurs de copie ne doivent pas fermer le lecteur emprunté. Un reset sans nouvelle source conserve l'entrée existante.

Témoin C/C++/CMake du paquet renouvelé : 12 exécutions réussies (dossier, ISO, stream mémoire et nouvelle racine FS virtuelle), aucune régression des entrées historiques. Les cinq fichiers VMG/VTS du DVD original sont préchargés en mémoire et tous les callbacks ne servent que ces données. Source virtuelle indisponible refusée avec statut d'erreur, zéro fermeture FS ; ouverture réussie, duplication, recherche secteur 0 avec premier NAV exact, reset, navigation complète dupliquée puis propriétaire et rejeu : 411 blocs + 2 NAV par parcours, un titre/chapitre. Stat 12, 28/28 ouvertures/fermetures dirs, 10/10 fichiers, 1313 lectures/53 seeks, fermeture FS unique après fermeture propriétaire. Hashes fixture inchangés. Six OELF D/R puis six depuis préfixes relocalisés ; même version amont 7.0.0 mais manifeste distinct de l'ancien paquet, lequel reste intact. Aucun test PS4 réel, les adaptateurs VFS applicatifs restent hors Kit.

## 🎬 libbluray statique 1.5.0

[Fournisseur Blu-ray générique](../toolchain/build-libbluray.sh), source [VideoLAN 1.5.0](https://download.videolan.org/videolan/libbluray/last/libbluray-1.5.0.tar.xz), SHA-256 f676408e91a5d321abf8b8d4dfdae36205c297dab5c54c3ec519639025f474a2 et signature GPG 65F7C6B4206BD057A7EB73787180713BE58D1ADC vérifiée. LGPL-2.1-or-later, SONAME amont 4.0.0, paquet 1.5.0. Notice incluse ; fournir sources correspondantes, notices et moyens de reliaison requis par la LGPL en redistribution statique. Aucun binaire publié.

Profil statique sans doublons : Meson 1.12.1, libudfread 1.2.0 externe, FreeType 2.15.0 (PC 26.7.20), Fontconfig 2.18.2, Expat 2.11.0, libxml2 2.15.4 avec catalogue explicite corrigé #390, zlib verrouillé transitivement. Depuis #410, libxml2 #406 et son identité zlib 1.4 exacte sont contrôlés au build, packaging et test ; autres fournisseurs identiques, anciens paquets restent qualifiés pour leurs manifestes propres. Fontes et métadonnées XML activées (XML_PARSE_NO_XXE et NONET, pas de nettoyage global libxml2). Les chemins config/polices/cache Fontconfig restent explicites par application. Le profil de FreeType autonome ne prétend pas disposer du profil typographique complet HarfBuzz/PNG/Brotli/bzip2. Aucun accès à un lecteur physique ni détection de montage ; fournir dossier absolu, fichier image régulier ou callbacks. Un échec du fournisseur I/O personnalisé ne retombe pas silencieusement sur le fichier natif. AACS/BD+ détectés sans chargement dynamique, refus observable avant lecture ; aucune clé ni composant de déprotection. BD-J absent, champ bdj_supported=0, aucun chargeur JVM implicite ni JAR, support légitime à qualifier distinctement. Aucun outil, exemples ou composant tiers implicite.

**Correction namespace #439 (deux profils).** L'ancien libbluray définit gc_free, et Mesa libgallium-26.0.8.a définit aussi ce symbole global. Les cinq fonctions internes du contrôleur graphique, toutes HIDDEN, sont nommées bd_gc_add_font/bd_gc_decode_ts/bd_gc_free/bd_gc_init/bd_gc_run ; aucune ancienne référence, en-têtes publics inchangés, seuls les cinq noms privés diffèrent. Aucune collision forte avec l'inventaire des archives SDK 5b55519. Liaison relocatable D/R des unités entières libbluray et extraction normale du vrai membre Mesa ralloc.c.o : gc_free et bd_gc_free coexistent. Ne pas utiliser whole-archive Mesa, qui attire des variantes Vulkan internes dupliquées et ne représente pas un consommateur.

```bash
./toolchain/test-libbluray-namespace.sh "$MODE" "$SDK" "$OLD_LIBBLURAY_PREFIX" "$NEW_LIBBLURAY_PREFIX"
```

Hôte 9/9 puis 9 relocalisés et D/R six OELF puis six relocalisés **par profil**. 20 fichiers/profil. Paire riche H 06b2a2208454d76c2e105700507510d9dafd9cd938bc722b84991c12603247ac, D 2774c7856693337b9a0cf5bc755340486ed99bd677db9b7e78e9927827062ae2, R fddf76f4f71d1a6479fea4dc3a4808ea6756ef2e15c1be13c4062f5d3b61ff39. Autonome H 4fba94cb42929644a7f93bbf5387c82eae8878b091b68bd8896e7edae15e78c1, D e48615747c692f22d1d9ab8500a8f75f3aa2423ed5afb857bb0d3071d518bb8a, R 683ced62315642c9174714f68603c33816a542eed4efb4ae9c6d8862f1972aea.

> [!WARNING]
> Les manifestes antérieurs #410/#432 restent immuables pour traçabilité, mais ne sont pas un fournisseur à retenir dans une application liant Mesa. Préférer les nouveaux profils #439 exacts et requalifier le consommateur. Aucun test PS4 réel.

**Profil typographique riche #432.** Même recette, paire finale FreeType/HarfBuzz et Fontconfig rich-final exacts (#425/#427), zlib1.4 unique, BZip2/PNG/Brotli, Expat/libxml2/UDFread identiques. Pour ce profil, ajouter `"$HB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX"` aux trois commandes ci-dessous après les arguments existants. CMake : fixer également `FREETYPE_FEATURE_PROFILE=rich-final`, FREETYPE_HARFBUZZ_ROOT et les quatre racines FT de dépendances exactes ; PC : liste fermée de tous préfixes, liaison groupée de la paire FT/HB et zlib absolue. Aucune duplication de FreeType ni du zlib, aucun mélange de profils. Aucun symbole global fort de libbluray en collision avec sa fermeture riche H/D/R. Cette preuve historique ne couvrait pas Mesa ; utiliser la correction namespace #439 ci-dessus.

Hôte C/C++/CMake 9/9 puis 9 relocalisés : mire BDMV locale originale dossier/UDF/callback, playlist0 93750 ticks, premier bloc/seek/rejeu, XML et 56 callbacks, empreintes intactes et cache désactivé explicite. D/R six OELF puis six depuis préfixes relocalisés, douze archives sélectionnées exactes. 19 fichiers/profil H 22c8b7203574d0e8a223a460a2ab348caf5d6d342385a2360051bda1c339eeef, D 01173eff6f22d87f42399a664f6f92b9275fda9fe5b56cdb37a87d08109ecbf4, R c963557c0f4a5e58624d45de8b8a6336d20ae413721fd4ce09beb1b66c55e4ad. Ancien profil autonome repassé H9/9 et D/R6 OELF sans modification. BD-J/lecteur physique/protections restent hors profil, aucun test PS4 réel ni promotion automatique.

La persistance optionnelle des propriétés de disque utilise uniquement un `LIBBLURAY_PROPERTIES_ROOT` absolu fourni par l'application ; sinon désactivée avec diagnostic visible, aucun cache HOME/XDG implicite. Ne pas confondre ce cache (heuristiques de playlist) avec le cache de fontes.

```bash
# Cible : ZLIB_PREFIX=$SDK, MODE=debug/release.
# Hôte : MODE=host, ZLIB_PREFIX=préfixe hôte source exact.
zlib_args=()
fixture_args=()
if [ "$MODE" = host ]; then
  zlib_args+=("$ZLIB_PREFIX")
  fixture_args+=("$FFMPEG" "$TSMUXER" "$GENISOIMAGE" "$ZLIB_PREFIX")
fi
./toolchain/build-libbluray.sh "$MODE" "$SDK" "$ARCHIVE" "$MESON_SCRIPT" \
  "$UDFREAD_PREFIX" "$FREETYPE_PREFIX" "$FONTCONFIG_PREFIX" "$EXPAT_PREFIX" "$LIBXML2_PREFIX" "$OUTPUT" "${zlib_args[@]}"
./toolchain/package-libbluray.sh "$MODE" "$UDFREAD_PREFIX" "$FREETYPE_PREFIX" \
  "$FONTCONFIG_PREFIX" "$EXPAT_PREFIX" "$LIBXML2_PREFIX" "$OUTPUT" "$ZLIB_PREFIX"
./toolchain/test-libbluray.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$UDFREAD_PREFIX" \
  "$FREETYPE_PREFIX" "$FONTCONFIG_PREFIX" "$EXPAT_PREFIX" "$LIBXML2_PREFIX" "$CREATE_FSELF" "${fixture_args[@]}"
```

CMake : fixer `LIBBLURAY_LIBUDFREAD_ROOT`, `LIBBLURAY_FREETYPE_ROOT`, `LIBBLURAY_FONTCONFIG_ROOT`, `LIBBLURAY_EXPAT_ROOT`, `LIBBLURAY_LIBXML2_ROOT`, `LIBXML2_ZLIB_LIBRARY` et `LIBXML2_ZLIB_HEADER_DIR` aux fournisseurs exacts, puis :

```cmake
find_package(libbluray 1.5.0 EXACT CONFIG REQUIRED PATHS "${LIBBLURAY_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE libbluray::bluray)
```

pkg-config : sélectionner uniquement les préfixes PC listés et zlib exact ; `pkg-config --static --cflags --libs libbluray`. [Témoin](../toolchain/test-libbluray.c), [générateur](../toolchain/make-test-bluray-fixture.sh) avec FFmpeg 7.0.2, tsMuxeR 2.7.0 et genisoimage 1.1.11 hôtes exacts : mire originale 720p24 une seconde, sans contenu tiers, image UDF logiciel (pas une preuve accès/format physique Blu-ray), XML original.

H/D/R construits RC0. H C/C++/CMake × dossier/image UDF/callback : neuf exécutions, playlist 0, un clip et chapitre, durée 93750 ticks, contenu M2TS brut intégral exact via bd_read_file, lecture playlist filtrée avec synchronisation MPEG-TS et seek/rejeu exact, XML original, 52 lectures callback. L'avertissement timestamp SPN 0 amont reste visible ; aucune prétention de décodage vidéo, menus HDMV interactifs, AVCHD distinct, rendu texte/graphique ou BD-J validés. Hashes image/dossier invariants, HOME/XDG isolés vides. Six OELF D/R puis six depuis préfixes relocalisés, fermeture statique exacte. Aucun test PS4 réel ni promotion automatique consommateur. Requalification #410 sur SDK 5b55519/zlib 1.4 et libxml2 #406 : H/D/R RC0, neuf témoins hôte dossier/UDF/callback et mêmes résultats playlist/seek/XML (56 callbacks sur flux synthétique), six OELF D/R puis six depuis préfixes relocalisés. 18 fichiers par profil ; manifestes D 0e9b603d1793e190c6618b277f22b440ec2c40615b6dfce28d6de8b4738e5d37 et R 4a0f38742b049cbd063fac93781629d240ae3140cd2ddde7d2e0e2e65c559e6c. Aucun accès physique/protection/BD-J ni mutation ancienne.

## 📀 libcdio 2.4.0 — images ISO9660 et UDF explicites

🟢 **Disposition active (#775).** Les trois manifestes H/D/R du paquet
Stat RAII b5a90f4 (PR #483 fusionnée, 189 fichiers, 3 800 375 octets
logiques) sont promus à l'identique vers
`ps4-kit-libcdio/active/{host,debug,release}` ; le résolveur historique
autorise cette seule relocalisation exacte des manifestes AVC.

🟢 **Consommation et retrait.** Kodi [#1089](https://github.com/Nabouna32/Kodi-PS4/pull/1089)
fusionnée avec CI verte : 53 tests ciblés, 1/29 recettes rejouée pour
matérialisation, 10 actions Ninja, cinq fermetures PC et trois archives
réellement liées avec symboles ISO. Sous garde C/WSL, workspace et recettes,
les inventaires et modes des 189 fichiers identiques ont été vérifiés ;
aucune référence absolue au chemin remplacé dans le graphe actif ni les
144 métadonnées des familles concernées. Retrait de b5a90f4 : 4 341 760
octets alloués libérés, trois manifestes relocalisés vérifiés après retrait.
La variante initiale 9a9a3f8 reste distincte. Aucune nouvelle compilation
libcdio ni essai matériel. Le paquet historique ne porte pas de marqueur
SDK générique ; `ps4-kit info` inventorie les fichiers mais refuse de
générer des arguments de build sans attestation SDK appropriée. Kodi a
sa propre preuve de compatibilité et de consommation.


Cinq fournisseurs statiques du même source [officielle 2.4.0](https://github.com/libcdio/libcdio-C/releases/tag/2.4.0), publication 12/08/2026, commit ee2f9e38 vérifié GitHub et SHA256 publié de l'archive contrôlé (pas de signature détachée de l'archive constatée). GPL-3.0-or-later et notices BSD UDF/NetBSD conservées ; aucune redistribution binaire du Kit. Version plus récente que 2.3.0 avec améliorations de contrôle des champs Rock Ridge/UDF et images ; aucune batterie d'entrées déformées.

Profil explicite : aucune macro pilote lecteur physique, aucun programme ou exemple, pilotes physiques/configuration dev volontairement exclus. Les chemins ISO/UDF sont des fichiers réguliers fournis par l'application ; vérification stat et fstat, ouverture lecture seule sans suivre le lien symbolique final, aucune découverte implicite, DRIVER_UNKNOWN et DRIVER_DEVICE refusés par cdio_open, aucun média par défaut. UDF ouvre directement son flux de fichier, sans recherche de lecteur préalable. Les autres drivers d'images nommés ne font pas partie de cette preuve. La bibliothèque n'autorise ni accès matériel réel ni manipulation de protections.

```bash
./toolchain/build-libcdio.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-libcdio.sh "$MODE" "$OUTPUT"
./toolchain/make-test-libcdio-fixture.sh "$GENISOIMAGE" "$FIXTURE"
./toolchain/test-libcdio.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$FIXTURE/kit.iso" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig" pkg-config --static --cflags --libs libiso9660++ libudf
```

CMake : CDIO 2.4.0 EXACT CONFIG, cibles CDIO::cdio, CDIO::cdio_cpp, CDIO::iso9660, CDIO::iso9660_cpp, CDIO::udf. Pas de fichiers libtool absolus, aucun chemin de build imposé. SDK1bec123, recette 9a9a3f8, 61 fichiers/profil. Hôte C/C++/CMake 4/4 deux fois : image ISO+UDF originale créée avec genisoimage, volume KITISO, Rock Ridge/Joliet, nom UTF-8 et texte exact, UDF même fichier et taille, C++ IFS et PVD, exception opération non prise en charge ; aucune découverte de média. D/R huit OELF puis huit depuis préfixes relocalisés et tables dynamiques #442, cinq archives réellement liées. Pas de test PS4 réel, débit, VFS d'application ni lecteur physique revendiqués.

Le paquet initial est conservé en lecture seule et son wrapper C++ Stat ne doit être utilisé qu'en propriété unique. #472 fournit un paquet distinct qui unifie les deux copies C internes avec `iso9660_stat_clone(const iso9660_stat_t*)`, nouvelle API libérant par `iso9660_stat_free`. Nom de fichier et allocation Rock Ridge indépendante, erreurs explicites errno (allocation/état), aucune libération de la source. Le wrapper C++ clone avant de libérer l'ancien contenu, self-assignment sans effet, move transfère la propriété (source vide), copie invalide/allocation échouée lève une exception. L'ancien paquet reste compatible avec ses usages sans copie ; ne jamais mélanger les nouveaux en-têtes et l'ancienne archive.

```bash
./toolchain/make-test-libcdio-fixture.sh "$GENISOIMAGE" "$FIXTURE" stat-copy
./toolchain/test-libcdio.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$FIXTURE/kit.iso" "$CREATE_FSELF" stat-copy
```

Hôte C/C++/CMake 4/4 deux fois, avec lecture ISO/Rock Ridge/Joliet/UDF historique et clone C régulier puis lien Rock Ridge relatif interne `LINK.TXT`→`README.TXT`, métadonnée jamais suivie. Après destruction de la source, noms/propriétés/texte du lien restent exacts. C++ copies indépendantes, copie/affectation sur propriétaire existant, self-assignment et move, source déplacée vide. Deux exécutables hôtes instrumentés AddressSanitizer (appels C et C++ avec `-fsanitize=address -fno-omit-frame-pointer`, fuite activée) passent sur la même image ordinaire ; archives non instrumentées, aucun test malformé. Régression paquet historique H4/4 normale sans copie. D/R quatre OELF par profil puis relocalisés et permanents, sections dynamiques vérifiées. Nouveau paquet recette b5a90f4, SDK1bec123, 62 fichiers par profil ; H 29c2031421d543387d618c9efcad2c5648e776a1fe4d9a9a22eb3c5bc15c61a1, D 46e787c18f1027e58512619d8c3da6a2e0efd8f20e4524fd17f525f571e94773, R 5193bf6febe4fe4f466d01075a193327336cee13655c58d5e5c670f707abb76e. Aucun ancien paquet modifié, aucune preuve nouvelle liée au lecteur physique. Les API IFS/ISO et champs de taille utilisés en 2.3.0 sont conservés dans le périmètre examiné, mais chaque consommateur doit vérifier lecture/seek/listing et sa fermeture avant migration (aucune substitution automatique ni validation console).

## 📡 Libdvbpsi 1.3.3 — tables MPEG-TS

La [version stable VideoLAN](https://download.videolan.org/pub/libdvbpsi/1.3.3/) répond à l’exigence VLC 3.0.24 (≥ 1.2.0). La recette [build-libdvbpsi.sh](../toolchain/build-libdvbpsi.sh) construit le fournisseur statique H/D/R, avec archive et notice LGPL-2.1-or-later exactes, 85 fichiers attestés par mode. pkg-config libdvbpsi ne référence que son préfixe. Lors d’une nouvelle construction D/R, la recette vérifie et enregistre le manifeste du SDK effectivement fourni, pas l’empreinte historique de la première construction. La provenance du fournisseur actif existant est inchangée ; hôte n’enregistre pas de fausse liaison SDK. L’archive, la notice et le profil restent contrôlés. Qualification 01/01/2027 04:48 (Paris), SDK 4e8f0fb : reconstruction témoin H/D/R isolée, PAT/PMT hôte et CRC vérifiés, ELF D/R 835 528 / 782 808 octets, marqueurs SDK réels et trois manifestes actifs inchangés. Archive altérée refusée avant création de la sortie. Aucun remplacement du fournisseur actif, aucun test PS4.

🟢 Test hôte test-libdvbpsi.c : génération et lecture PAT/PMT, CRC invalides rejetés, programme 42, pistes AVC/AAC et PID exacts. Liaisons Orbis Debug/Release passées, pas d’exécution réelle. Les empreintes des trois préfixes sont dans [le verrou actif](../toolchain/libdvbpsi-active.lock.json). [VLC #46](https://github.com/Nabouna32/VLC-PS4/pull/46) fusionnée : l’ELF Orbis lie les modules officiels ts et mux_ts, le symbole dvbpsi_packet_push et une archive libdvbpsi issue du fournisseur actif, avec 294 modules et 44 fournisseurs vérifiés. Lecture hôte qualifiée (#17, #79 VLC) ; perte de fin au remultiplexage fichier suivie séparément dans [VLC #80](https://github.com/Nabouna32/VLC-PS4/issues/80). Qualification console ultérieure dans la grille VLC ; aucune exécution matérielle déduite.


## 🎞️ libEBML 1.4.7 et libMatroska 1.7.2

Fournisseur statique commun, indépendant du démarrage et du SDK de base. Les [sources officielles Matroska](https://www.matroska.org/downloads/libraries.html) (LGPL-2.1-or-later) ont été contrôlées par SHA512 et signature GPG, avec la clé publiée par Matroska. [Verrou des sources](../toolchain/matroska.lock.json) et [verrou des trois profils](../toolchain/matroska-active.lock.json).

🟢 Qualification hôte : écriture et lecture d'un titre UTF-8 EBML/Matroska, via CMake et pkg-config. Les deux bibliothèques et UtfCpp 4.2.1 sont les fournisseurs attestés ; correction limitée à la métadonnée CMake statique installée (déclaration de la dépendance UtfCpp). Les métadonnées pkg-config sont relocalisables et les licences conservées.

🟢 Liaison Orbis Debug et Release : les deux témoins indépendants lient les archives statiques. 77 fichiers attestés par profil ; manifestes vérifiés après déplacement du candidat.

🟢 01/01/2027 06:55 (Europe/Paris) : trois constructions neuves H/D/R et
deux témoins CMake/pkg-config par profil sur SDK bcac9dd (manifeste
eecdddcf). Les 78 fichiers par profil incluent le nouveau marqueur de
fermeture UtfCpp réelle (35ba8b06) ; manifestes H 8c7e0e83, D f5d9ab30,
R 32c918c7. Le SDK choisi et la fermeture d'en-têtes sont vérifiés avant
et après. Sources/licences et métadonnées conservées. Les trois actifs
historiques restent intacts ; le vérificateur de transition lit maintenant
les deux archives sous sources du verrou et reconnaît l'absence de
modification pertinente, sans reconstruire pour consommer le SDK courant.

🔵 VLC : module Matroska lié dans le jalon 7feadc1 sur SDK bcac9dd ; aucune validation de lecture PS4 réelle. Kodi conserve son démultiplexage officiel FFmpeg sans dépendance ajoutée.
