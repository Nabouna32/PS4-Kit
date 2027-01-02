# 📝 PS4 Kit — Journal des changements

> Version : 1.128 | Dernière mise à jour : 2026-12-30 21:58 (Europe/Paris)

## 📦 Depuis 0.1.0-alpha.3 · Non publié

- [Modules PRX de laboratoire #746](samples/module-check/README.md) — liaison C autonome et vérification des tables natives, hors pilote applicatif.

- [LibYAML 0.2.7 #688](docs/fournisseurs.md#-libyaml-027-statique--analyse-et-émission-yaml) : parseur/émetteur C, limite de profondeur, qualification H/D/R et relocation.

- [Contrat de vibration Pad #685](docs/entrees-orbis.md) : conversion d’amplitude et fenêtre temporelle sans appel matériel.

- [Création de projet #683](docs/integration.md#-créer-une-application-indépendante) : commande ps4-kit new, modèle C/C++ et presets D/R.

- [Inventaire global #681](docs/integration.md#-consulter-le-sdk-installé) : tous les fournisseurs actifs, y compris paire FreeType/HarfBuzz et OpenSSL hôte.

- [Libsamplerate 0.2.2 #679](docs/fournisseurs.md#-libsamplerate-022-statique--conversion-de-fréquence) : cinq modes SRC facultatifs, tests numériques C/C++ et liens H/D/R qualifiés ; aucun changement Kodi.

- [Consultation des fournisseurs #677](docs/integration.md#-consulter-le-sdk-installé) : `info --provider` vérifie les préfixes actifs, versions/profils et identité SDK déclarée.

- [json-c 0.19 #675](docs/fournisseurs.md#-json-c-019-statique--json-en-c) : API JSON C, sondes de symboles Orbis, qualification H/D/R et orchestrateur de fournisseurs partagé. Aucun essai console.

- [Libconfig 1.8.3 #673](docs/fournisseurs.md#-libconfig-183-statique--configuration-c-et-c) : moteur C unique et interface C++ facultative, paquets H/D/R qualifiés ; aucun essai console.

- [Consultation SDK #671](docs/integration.md#-consulter-le-sdk-installé) : inventaire vérifié en texte ou JSON, sans compilation ni exécution console.

- [Contrat tactile et mouvement #217](docs/entrees-orbis.md#-pavé-tactile-et-mouvement--217) : validation C/C++ réutilisable des contacts, bornes réelles et vecteurs finis ; sonde consommant le contrat, tests hôtes et liens D/R sur SDK actif avec en-tête candidat. Aucun essai console.

- [Horloge monotone #651](docs/sdk-llvm22.md#-conversion-rapide-de-lhorloge-monotone--651) : TSC antérieur/débordement refusés, fournisseur noyau réel et compteur diagnostique atomique ; Hôte et objets Orbis vérifiés.

- [Inventaire public #649](docs/sdk-llvm22.md#-inventaire-des-en-têtes-publics--649) : 20 en-têtes et un détail fournisseur privé classés, cible CMake `PS4Kit::Mouse` candidate et contrôle de non-oubli.

- [Garde stdio #647](docs/lifecycle.md#-verrou-partagé-stdio--647) : erreurs pthread traitées, aucun appel partagé sans verrou, errno et profondeur préservés ; 11 tests hôte et objets D/R.

- [Mémoire SIMD #645](docs/sdk-llvm22.md#-opérations-mémoire-simd-du-runtime-645) : `memmove` sans comparaison de pointeurs d’objets distincts, bornes par soustraction, tests ASan/UBSan et pages protégées ; chemin SSE2 conservé.

- [statvfs #643](docs/volumes.md#fournisseur-natif-statvfs-643) : validation du relevé natif avant conversion, sortie préservée sur erreur, contrôles hôte et liaison D/R.

- [Volumes #641](docs/volumes.md) : succès incomplets refusés, identité zéro et volume plein distincts de l’indisponibilité, C/C++ H/D/R ; aucun accès matériel supplémentaire.

- [Sonde tactile et mouvement Pad #217](samples/pad-status-check/README.md) : contrôles hôte et ELF D/R, compteurs agrégés, aucun réglage modifié ; matériel à qualifier.

- [Sonde système #608](samples/system-info-check/README.md) : six lectures bornées, 20 validations hôte, ELF D/R, aucune donnée matérielle revendiquée.

Préversion en sources pour les développeurs C et C++. PS4 Kit utilise désormais un seul contrat de compilation. [Migrer les applications](docs/sdk-llvm22.md) avec un nouvel export et des dépendances recompilées.
- [GLM 1.0.3](docs/integration.md#-glm-103-en-c17-et-c20) : port header-only existant attesté par manifeste, version CMake et PC relocalisables ; paquet commun et témoins H/D/R, aucun SDK modifié ni essai console.
- [CrossGUID 0.2.3](docs/fournisseurs.md#-crossguid-statique-023--uuid-v4) : UUID v4 C++ statique générique, entropie stricte et erreur explicite, archive unique PC/CMake relocalisée H/D/R, cinq gardes CMake et échec hôte contrôlé ; aucun test console.
- [LibRaw 0.22.3](docs/fournisseurs.md#-libraw-statique-0223--photos-rawdng) : fournisseur statique thread-safe, JPEG/LCMS2/zlib exacts, mire DNG originale 64×64 et développement RGB hôte, H/D/R et relocation ; aucun essai console.
- [CPython uname](docs/fournisseurs.md#-disponibilité-de-uname-sur-orbis-554) : stub ENOSYS identifié dans libc verrouillée, API cible non exposée, comportement amont conservé ; hôte inchangé, nouveau paquet D/R, aucune promotion.
- [CPython chemins explicites](docs/fournisseurs.md#-chemins-pyconfig-explicites-552) : PyConfig isolé complet conserve ses six sorties sans sonde venv facultative, comportement normal et erreurs inchangés ; nouveau paquet c9cef58 H/D/R et relocation, aucune promotion, #357 et #554 restent distincts.
- [MariaDB 3.4.12](docs/network-contract.md#-repack-des-en-têtes-et-qualification-avc-550) : deux conventions d’en-têtes, repack sans rebuild, reliaison c9cef58 et SQL/TLS hôte isolé (commit/rollback, requête paramétrée, compression et refus TLS), aucun test console.
- [Contrat des ouvertures relatives](docs/volumes.md#-ouverture-relative-et-confinement) : wrappers `*at` de compatibilité non assimilables à un confinement natif, capacité à laisser désactivée sans primitive attestée.
- [libavif 1.4.2](docs/fournisseurs.md#-libavif-statique-142--image-av1) : AVIF statique, profils full et decode sans AOM, mires YUV444 8/10/12 alpha/Exif/XMP et YUV420 originales, H/D/R relocalisés et contraintes exactes ; aucun test console.
- [Compatibilité historique AVC](docs/sdk-llvm22.md#-extension-des-reliaisons-historiques-545) : 166 manifestes intègres, 37 groupes D/R relinkés (236 contrôles OELF), JSON en-têtes et témoins historiques exacts, aucun retag ni promotion.
- [FFmpeg 9.1 riche LGPL3](docs/video-codecs.md#-profil-riche-lgpl3) : fournisseurs statiques explicites, AV1/VP8/VP9/Opus/Vorbis et SoXR hôte sur témoins synthétiques, filtres ASS déclarés, H/D/R relocalisés ; aucun test console.
- [SoXR 0.1.3](docs/integration.md#-soxr-statique-013--conversion-pcm) : conversion PCM statique scalaire/SIMD, flux, flush, silence, impulsion et ratio variable, H/D/R relocalisés et candidat AVC relinké ; aucun test console.
- [Export session AVC](docs/sdk-llvm22.md#-export-additif-session-avc-et-compatibilité-bornée) : candidat c9cef58 additif, 2926 fichiers inchangés, 162 manifestes intègres, H/D/R session et 16 groupes relink D/R ; aucun SDK consommateur promu.
- [MariaDB Connector/C 3.4.12](docs/network-contract.md#-mariadb-connectorc-statique-3412--client-sql) : client SQL statique OpenSSL/zlib/Zstd exacts, plugins statiques et garde FD, API locale et H/D/R relocalisés ; aucune connexion SQL réussie ni test console.
- [libaom 3.15.3](docs/video-codecs.md#-libaom-statique-3153--av1) : encodeur/décodeur AV1 statique 8/10/12 bits, H/D/R et fermeture relocalisées, mires originales et audit statique pile ; aucun test sur console.
- [SpeexDSP 1.2.1](docs/integration.md#-speexdsp-statique-121) : DSP statique float/SSE, rééchantillonnage float/PCM16, prétraitement, écho et jitter sur mires originales, H/D/R relocalisés.
- [WavPack 5.9.0](docs/integration.md#-wavpack-statique-590) : encodeur/décodeur PCM24 et DSD natif, threads/ASM/legacy compilés, PCM et DSD exacts hôte, seek et refus entrée invalide, H/D/R relocalisés.
- [libmpg123 1.34.1](docs/integration.md#-libmpg123-statique-1341) : décodeur MPEG audio statique facultatif, PIC sans réseau/programmes, fermeture libm, décodage PCM silencieux exact et H/D/R relocalisés ; aucun test sur console.
- [libopusenc 0.3](docs/integration.md#-libopusenc-statique-03) : encodeur Ogg Opus haut niveau statique sur Opus exact, six objets ELF sans archive imbriquée, callbacks/pull et lecture Opusfile locale, H/D/R relocalisés.
- [libvpx 1.17.0](docs/video-codecs.md#-libvpx-statique-1170--vp8vp9) : VP8/VP9 8/10/12 bits, ELF64 SIMD dispatch, Debug optimisé pour piles bornées par avertissement SDK, trames synthétiques et H/D/R relocalisés.
- [Compatibilité LibArchive/LZ4](docs/sdk-llvm22.md#-compatibilité-bornée-du-correctif-wchar) : six manifestes historiques ajoutés à la preuve bornée SDK1bec123, audit sources et 18 OELF D/R relinkés ; aucun retag ni reconstruction.
- [Audio Xiph H/D/R](docs/integration.md#-audio-xiph-statique-hdr) : recette historique généralisée, cinq fournisseurs immuables PC/CMake, FLAC++ ajouté, Opus/Vorbis/Ogg/FLAC mémoire et fermeture historique SDL2_mixer vérifiées ; Opusfile local sans HTTP.
- [LibTIFF riche](docs/fournisseurs.md#-profil-tiff-riche-avec-lerc-et-libdeflate) : LERC sans perte et flottants à erreur bornée, compression supplémentaire Deflate/Zstd, chemin libdeflate démontré en strip complet et coexistence zlib, ancien profil préservé.
- [LERC 4.3.1](docs/fournisseurs.md#-lerc-statique-431--compression-raster-numérique) : compression raster numérique statique, C API avec fermeture C++ ABI explicite, masque et erreur bornée sur mires originales, H/D/R relocalisés.
- [Libdeflate 1.27](docs/fournisseurs.md#-libdeflate-statique-127) : compression/décompression raw/zlib/gzip statique PIC, dispatch SIMD amont, coexistence zlib1.4 vérifiée et H/D/R relocalisés.
- [LibTIFF 4.7.2](docs/fournisseurs.md#-libtiff-statique-472--cc-codecs-et-bigtiff) : C/C++ statique, fermeture zlib/XZ/Zstd/JPEG8/12/WebP exacte, codecs TIFF et BigTIFF synthétiques, profils H/D/R relocalisés ; mmap cible et codecs non qualifiés désactivés.
- [TinyXML legacy 2.6.2](docs/fournisseurs.md#-tinyxml-legacy-statique-262) : variante STL repack 2.6.2_2 exacte, quatre sources non modifiées et coexistence TinyXML2, DOM Unicode H/D/R relocalisés ; compatibilité historique seulement.
- [WebP 1.6.0](docs/fournisseurs.md#-webp-statique-160--image-animation-et-sharpyuv) : codec/animation/mux/demux statiques SIMD, SharpYUV séparé avec dépendance threads exacte, témoins image originaux et H/D/R relocalisés.
- [libjpeg-turbo 3.2.2](docs/fournisseurs.md#-libjpeg-turbo-statique-322--jpeg-et-turbojpeg-simd) : JPEG v6b/TurboJPEG SIMD statiques, zlib1.4 exact sans duplication, 8/12/16 lossless et PNG RGB synthétiques, H/D/R relocalisés.
- [FlatBuffers 26.12.11](docs/fournisseurs.md#-flatbuffers-261211--flatc-hôte-et-runtime-c-assortis) : flatc source et parser statique hôte, runtime en-têtes cible assorti, génération CMake sans fallback, schémas synthétiques et H/D/R relocalisés.
- [fstrcmp 0.7.D001](docs/fournisseurs.md#-fstrcmp-statique-07d001) : comparaison statique réentrante, scores vides et allocation corrigés, PC/CMake exacts, archive pure et H/D/R relocalisés ; locale Orbis non testée.
- [LZO 2.10](docs/fournisseurs.md#-lzo-statique-210) : statique PIC, correctif produit officiel, LZO1X-1/999 et LZO1F-1 ordinaires, PC/CMake et H/D/R relocalisés ; GPL2+ et aucun binaire publié.
- [PCRE2 10.50](docs/fournisseurs.md#-pcre2-statique-1050--unicode-sans-jit) : interprète Unicode trois largeurs/POSIX statique, signatures source/tag vérifiées, JIT explicitement absent, H/D/R relocalisés.
- [TinyXML2 11.0.0](docs/fournisseurs.md#-tinyxml2-statique-1100) : DOM statique C++17, backport produit officiel épinglé, PC/CMake exacts, Unicode mémoire/fichier et H/D/R relocalisés ; aucun test console.
- [Limites wchar_t](docs/sdk-llvm22.md#-limites-du-type-wchar_t-orbis) : alignement des copies publiques sur le compilateur UTF16, archives/runtime inchangés, deux ordres d’inclusion C/C++ D/R.
- [libssh : contrat FD](docs/network-contract.md#-libssh-0122-client-statique-sshsftp) : helper partagé arg3 fcntl, flags et non-héritage vérifiés des sockets neufs, fermeture unique en échec. Ancien paquet c45d54f non promu, nouveau fournisseur qualifié hors console.
- [CPython 3.14.11 / zlib1.4](docs/sdk-llvm22.md) : fournisseur hôte Kit et SDK1bec123 exacts, fermeture OpenSSL, ZIP cinq formats incl. ZSTD et garde FD ; débogage de processus/uuid non qualifiés désactivés, #357 toujours bloquant.
- [libcdio 2.4.0](docs/video-codecs.md#-libcdio-240--images-iso9660-et-udf-explicites) : cinq bibliothèques C/C++ ISO/UDF, profil fichier régulier explicite sans lecteur/découverte, Rock Ridge/Joliet et UDF synthétiques, fermeture D/R.
- [libssh 0.12.2 client](docs/network-contract.md#-libssh-0122-client-statique-sshsftp) : fournisseur statique OpenSSL/zlib, configuration et confiance explicites, clés mémoire et liaison SFTP, ni serveur/commande ni transfert SSH prétendu.
- [Little CMS : MLU Unicode](docs/fournisseurs.md#-little-cms-statique-220-icc) : UTF16/32 corrigés (longueurs/offsets ICC, suffixes partagés), aucune dépendance libc wcslen implicite, profils originaux multilingues hôte et wchar16 isolé, nouvelle qualification D/R.
- [Little CMS 2.20](docs/fournisseurs.md#-little-cms-statique-220-icc) : ICC mémoire et transformations colorimétriques, ABI wchar16 et surrogate corrigés ; limite MLU nonBMP wchar32 résolue dans le lot suivant.
- [libplist 2.9.1](docs/fournisseurs.md#-libplist-statique-291) : fournisseur C/C++ de formats plist, Unicode et entropie explicite, fermeture D/R qualifiée.
- [libarchive avec LZ4](docs/fournisseurs.md#-profil-libarchive-avec-lz4-1120) : profil natif supplémentaire, tar.lz4 mémoire et fichier indépendant, historique core préservé.
- [LZ4 1.12.0](docs/fournisseurs.md#-lz4-statique-1120) : compression statique blocs/HC/dictionnaire/frames, API et fermeture D/R qualifiées.
- [libarchive 3.8.12](docs/fournisseurs.md#-libarchive-statique-3812-archives-en-lecture) : archives mémoire/fichier explicite, compression et XAR XML/SHA256, aucun filtre externe, fermeture statique relocalisée.
- [nlohmann/json 3.12.0](docs/fournisseurs.md#-nlohmannjson-3120-en-têtes-c) : paquet C++ d'en-têtes générique, formats JSON et binaires, exceptions et liaison Orbis qualifiées.
- [libass 0.17.5](docs/fournisseurs.md#-libass-statique-0175--rendu-ass-riche) : rendu ASS Unicode avec pile typographique riche, ASM et segmentation vérifiés, fermeture statique relocalisée.
- [libunibreak 8.0.1](docs/fournisseurs.md#-libunibreak-statique-801--unicode-1700) : segmentation Unicode17 attestée, conformance hôte et liaison C/C++/CMake relocalisée.
- [FriBidi 1.0.18 / Unicode18](docs/fournisseurs.md#-fribidi-statique-1018--unicode-1800) : corrige tables dist14 périmées, générateurs natifs et tables réellement compilées exactes H/D/R, conformance Unicode18, témoins bidi, OELF et relocation.
- [create-fself 1.3 candidat](docs/sdk-llvm22.md#-create-fself-13--candidat-correction-table-de-sections-elf-437) : corrige débordement offset SHT_DYNAMIC, propage erreur, tests ELF synthétiques, métadonnées seules modifiées, TagLib/Exiv2 D/R sans avertissement, reproductibilité bit-à-bit. Outil actif inchangé.
- [libbluray : namespace contrôleur graphique](docs/video-codecs.md#-libbluray-statique-150) : cinq fonctions privées HIDDEN renommées bd_gc_*, API publique identique, vraie extraction Mesa ralloc.c.o et zéro collision symboles forts, nouveaux profils riche/autonome H/D/R relocalisés. Anciens paquets immuables non promus avec Mesa.
- [Exiv2 0.28.9 statique](docs/fournisseurs.md#-exiv2-statique-0289) : PNG/BMFF/Brotli, zlib1.4 et iconv libc, métadonnées TIFF/PNG/JXL originales, H/D/R relocalisés. XMP/video #440 et avertissement outil Debug #437 documentés, aucun test console.
- [TagLib 2.3.2 statique](docs/fournisseurs.md#-taglib-statique-232) : C++ et binding C, UtfCpp/zlib1.4 exacts, métadonnées Unicode WAV/FLAC/MP3 et PCM préservé, titre ID3 compressé, D/R relocalisés. Avertissement outil OELF Debug #437 documenté, aucune exécution cible.
- [UtfCpp 4.2.1 header-only](docs/fournisseurs.md#-utfcpp-421-header-only) : en-têtes exacts, C++17/C++20/CMake, Unicode non-BMP, paquet unique relocalisable H/D/R et OELF, aucun test console.
- [libbluray 1.5.0 riche](docs/video-codecs.md#-libbluray-statique-150) : paire typographique finale, fermeture douze archives et zlib1.4 exacts, BDMV original local hôte, D/R relocalisés, aucune collision de symboles dans la fermeture, ancien autonome revalidé.
- [TLS/MHD : compatibilité SDK zlib1.4](docs/network-contract.md) : preuve distincte des deux exports, aucune intersection symboles modifiés, 12 OELF et closure relocalisée ; archives historiques inchangées, aucune reconstruction ni retag.
- [pugixml 1.16 statique](docs/fournisseurs.md#-pugixml-statique-116) : DOM/XPath C++17/C++20, UTF-8/UTF-16, métadonnées PC/CMake et profils H/D/R relocalisés, aucun test console.
- [Fontconfig 2.18.2 riche](docs/sdk-llvm22.md) : fermeture finale FT/HB, zlib1.4 et Expat exacts ; recherche de polices et cache hôte, D/R relocalisés, ancien autonome revalidé, cycle #389 complet sans promotion automatique.
- [Paire FreeType/HarfBuzz riche finale](docs/fournisseurs.md#-paire-finale-riche-freetype-2150--harfbuzz-1520) : cycle statique fermé, sans archive FT bootstrap, 55 appels réels hb_shape depuis auto-hint FT sur hôte, glyphes/PNG/vector/subset, H/D/R relocalisés et source CMake vérifiées. Fontconfig final à suivre.
- [HarfBuzz 15.2.0 intermédiaire](docs/fournisseurs.md#-harfbuzz-1520--étape-intermédiaire-du-profil-typographique-riche) : shaping latin/arabe, SVG/PDF, raster PNG et subset hôte, D/R relocalisés, dix archives exactes. Étape avant FreeType final, aucune promotion runtime.
- [FreeType riche bootstrap](docs/fournisseurs.md#-freetype-2150-facultatif) : même recette, zlib/BZip2/PNG/Brotli externes, glyphes gzip/bzip2/WOFF2 et couleur PNG testés sur hôte, D/R liés ; intermédiaire non promu, HarfBuzz/final à qualifier.
- [libpng 1.6.59 statique](docs/images.md#-libpng-1659-statique) : fournisseur générique avec zlib 1.4 exacte, SSE x86 compilée, témoin RGBA hôte et D/R relocalisés.
- [librtmp 2.6 requalifié](docs/network-contract.md#-librtmp-26--api-0x020300-client-statique) : OpenSSL/zlib 1.4 exacts, témoins RTMP/RTMPS client et OELF relocalisés, confiance inchangée.
- [libcurl 8.24.0 requalifié](docs/network-contract.md) : OpenSSL/zlib 1.4 exacts, HTTP1/H2 loopback et D/R relocalisés, PC/CMake/curl-config ; aucun remplacement historique SMB/NTLM.
- [libbluray 1.5.0 requalifié](docs/video-codecs.md#-libbluray-statique-150) : fermeture libxml2/zlib 1.4 exacte, neuf témoins BDMV synthétiques et OELF D/R relocalisés, aucun lecteur physique ni protection.
- [libxslt/EXSLT requalifié](docs/fournisseurs.md#-libxslt-statique-1145--exslt-0825) : libxml2/zlib 1.4 exacts, transformation hôte et D/R relocalisés, politique I/O inchangée.
- [libxml2 2.15.4 sur zlib 1.4](docs/fournisseurs.md#-libxml2-statique-2154) : identité version/archives/deux headers et PC/CMake exacts, témoins XML/gzip/catalogue et OELF D/R, sans substitution ancienne.
- [libsmb2 7.0.0 requalifié](docs/network-contract.md) : OpenSSL/zlib 1.4 exacts, trois archives tracées, témoins hôte et OELF D/R relocalisés ; contrat transport inchangé.
- [OpenSSL 3.5.10 sur zlib 1.4](docs/network-contract.md) : identité version/archives/en-têtes, PC/CMake exacts, chemins runtime virtuels sans build, confiance explicite, nouveaux paquets relocalisés D/R.
- [zlib 1.4](docs/sdk-llvm22.md#-zlib-14--fournisseur-unique-du-sdk) : fournisseur statique unique d'un nouvel export immuable, Mesa reconstruite, ABI comparée, témoins hôte et liaisons Orbis D/R ; aucune promotion automatique.
- Retrait du raccordement optionnel LibJbc des nouveaux exports : aucun module, test ou intégration active ; historiques et exports existants préservés.
- [librtmp 2.6](docs/network-contract.md) : fournisseur client RTMP/RTMPS standard, OpenSSL exact, aucun SWF/RTMPE ni serveur, confiance explicite, témoins locaux synthétiques et liaisons Orbis D/R sans exécution cible.
- [libcurl 8.24.0](docs/network-contract.md) : fournisseur statique moderne sur OpenSSL/zlib/Brotli/Zstd/nghttp2/IDNA exacts, HTTP1 et H2 h2c/TLS1.3 locaux, fermeture et certificat vérifiés, PC/CMake/curl-config relocalisés ; SMB/NTLM retirés amont, aucun remplacement automatique.
- [DVDNav filesystem explicite](docs/video-codecs.md#-filesystem-dvd-video-explicite) : entrée générique DVDRead callbacks, transfert ownership après succès complet, duplication/recherche/reset/rejeu sur FS mémoire synthétique, D/R relocalisés sans exécution cible.
- [libxslt 1.1.45 / EXSLT 0.8.25](docs/sdk-llvm22.md) : fournisseur statique sur libxml2 corrigé, ressources explicites, transformations hôtes et liaisons Orbis D/R sans exécution cible.
- [libbluray 1.5.0](docs/video-codecs.md) : fournisseur statique sur cinq paquets Kit exacts, profil légal sans lecteur physique ni BD-J, playlist et métadonnées BDMV synthétiques sur hôte, liaisons Orbis D/R sans exécution cible.
- [Catalogue libxml2 explicite](docs/fournisseurs.md#-libxml2-statique-2154) : supprime la valeur implicite du chemin de build, préserve la résolution catalogue API/env et requalifie le paquet H/D/R relocalisable.
- [Fontconfig 2.18.2](docs/sdk-llvm22.md) : sélection de polices générique statique sur FreeType/Expat Kit exacts, configuration et cache explicites, témoins hôtes et liaisons Orbis D/R sans exécution réelle.
- [FreeType 2.15.0 précompilé](docs/sdk-llvm22.md) : export relocalisable de la cible Kit existante, métadonnées/glyphes hôtes, six liaisons Orbis D/R, zlib interne sans collision ; pas de deuxième recette.
- [libxml2 2.15.4](docs/sdk-llvm22.md) : fournisseur statique XML, entropie sans repli faible, XPath/XSD/C14N/writer/gzip et politique ressources explicite qualifiés sur hôte, liaisons Orbis D/R sans exécution cible.
- [libdvdnav 7.0.0](docs/video-codecs.md) : navigation DVD-Video statique sur DVDread Kit exact, titre/chapitre, événements, STOP/reset/rejeu sur dossier/ISO/callback hôte, liaisons Orbis D/R sans exécution cible.
- [libdvdread 7.1.1](docs/video-codecs.md) : fournisseur statique DVD-Video en lecture seule, sans CSS ni découverte optique, trois entrées synthétiques qualifiées hôte et liens Orbis D/R ; aucun accès matériel.
- [libudfread 1.2.0](docs/video-codecs.md) : fournisseur statique UDF générique en lecture seule, image synthétique fichier/callback qualifiée sur hôte, liens Orbis D/R, sans accès matériel.
- [FFmpeg 9.1](docs/video-codecs.md) : fournisseur statique facultatif, profils LGPLv3/GPLv3 explicites, six archives et chaîne de dépendances verrouillée, témoins multimédias synthétiques et garde FD réseau ; exécution console non validée.
- [dav1d 1.5.5](docs/video-codecs.md) : fournisseur statique AV1 logiciel, dispatch CPU, mires synthétiques 8/10 bits qualifiées sur hôte et liaisons Orbis D/R, sans mesure console.
- [nghttp2 1.72.0](docs/network-contract.md) : fournisseur statique HTTP/2, deux streams en mémoire et liaisons Orbis D/R qualifiés ; aucun réseau ni exécution cible.
- [Brotli 1.2.1](docs/sdk-llvm22.md) : fournisseur statique encodeur/décodeur/dictionnaire commun, qualification hôte des flux synthétiques et liaisons Orbis D/R, sans exécution cible.
- [libsmb2 7.0.0](docs/network-contract.md) : fournisseur statique, crypto fail-closed, SMB 3.1.1 signé/chiffré, lecture et srvsvc 0/1/2 qualifiés sur boucle locale ; liaisons Orbis, sans validation matérielle.
- [Contrat FD POSIX](docs/sdk-llvm22.md) : helper opt-in, vérification après modification des drapeaux et refus/fermeture contrôlés, intégration CPython et tests hôtes/mock TCP/TLS ; comportement Orbis non validé, #357 reste bloquant.
- [CPython 3.14.11](docs/sdk-llvm22.md) : runtime embarqué statique générique, compression.zstd, TLS, XML, SQLite et bibliothèque standard ZIP ; dépendances exactes, qualification hôte/liaisons Orbis, sans extensions natives dynamiques ni closures.
- [libffi 3.8.3](docs/network-contract.md) : fournisseur statique relocalisable, ABI appel seul sur Orbis sans closures et callback hôte qualifié.
- [bzip2 1.0.8](docs/sdk-llvm22.md) : fournisseur statique, buffers/streaming concaténé et stdio, préfixes relocalisables et qualification hôte/liaisons Orbis.
- [Expat 2.11.0](docs/sdk-llvm22.md) : parseur XML UTF-8 statique, DTD/NS, politiques de ressources et entropie sans repli faible ; qualification hôte et liaisons Orbis.
- [SQLite 3.55.0](docs/sdk-llvm22.md) : fournisseur statique SQL, WAL, FTS/JSON/RTree/Geopoly/math/Session ; contrat VFS Orbis avec identité et verrous POSIX, migration synthétique 3.39.4, qualification hôte/liaisons Orbis, sans accès aux données utilisateur.
- [Zstandard 1.6.0](docs/sdk-llvm22.md) : fournisseur statique compression, streaming multithread et dictionnaires, préfixes relocalisables et qualification hôte/liaisons Orbis.
- [OpenSSL 3.5.10 LTS](docs/network-contract.md) : fournisseur statique général distinct de GnuTLS, crypto/TLS/zlib qualifiés sur hôte et liens C/C++ Orbis, sans exécution console.
- [liblzma 5.8.5](docs/sdk-llvm22.md) : compression XZ/LZMA statique, préfixes relocalisables et CMake/pkg-config ; tests hôtes et liaisons Orbis, sans exécution console.
- [libmicrohttpd 1.0.11](docs/network-contract.md) : recette statique HTTP/HTTPS, Basic et Digest SHA-256, préfixes par profil ; qualification hôte et liaison C/C++ Orbis, sans activation de serveur ni test console.
- [GnuTLS 3.8.14](docs/network-contract.md) : préfixe statique autonome avec dépendances épinglées, notices, PKCS#11 local et consommation pkg-config ; sans activation dans l’export SDK ni validation sur console.
- [FreeType 2.15.0](docs/sdk-llvm22.md) en option pour charger des polices et produire des glyphes sans dépendre de SceFreeType.
- [libwebp 1.6.0](docs/sdk-llvm22.md) ajoute le décodage et le démultiplexage statiques WebP, seuls ou avec SDL2_image.
- [SDL2_image 2.8.12](docs/sdk-llvm22.md) en option pour C et C++, avec PNG et JPEG intégrés à la bibliothèque statique. Les sondes C et C++ contrôlent un PNG et un JPEG en mémoire sans accès au disque.
- Le manifeste v2 supprime les identifiants de profil et le sélecteur ABI. [Migrer les consommateurs](docs/sdk-llvm22.md).

| Domaine | Changement |
|---|---|
| [Prise en main](README.md) | Aide et erreurs plus précises pour `./ps4-kit check`. |
| [Export LLVM 22](docs/sdk-llvm22.md) | Pilotes Autoconf, comparaison d’exports et vérification des empreintes attendues. Alignement TLS sur 32 octets et contrat de fichiers indépendant de Mesa. |
| [Stockage](docs/volumes.md) | Détection par chemin sans mesure de capacité obligatoire. `statvfs` n’attend plus un écrivain sur un tube nommé. |
| [VideoOut](docs/videoout.md) | Relecture en cache privilégiée, copie compacte, retrait du dernier tampon et mesure facultative des confirmations. |
| [Images](docs/nv12.md) | Vue CPU sans copie pour NV12 linéaire et outils de mesure et de copie P010LE. |
| Direct3D 9 expérimental | Bandes de triangles, découpage, mélange alpha et textures X8 opaques. |
| [Applications](docs/integration.md) | Modes Debug et Release, contrôle ELF FreeBSD et en-têtes autonomes ([#203](https://github.com/Nabouna32/PS4-Kit/issues/203), [#231](https://github.com/Nabouna32/PS4-Kit/issues/231), [#242](https://github.com/Nabouna32/PS4-Kit/issues/242)). |
| [Capacités](docs/capacites-orbis.md) | Inventaire des interfaces et distinction entre présence dans le SDK et disponibilité observée ([#229](https://github.com/Nabouna32/PS4-Kit/issues/229), [#232](https://github.com/Nabouna32/PS4-Kit/issues/232)). |
| [Cycle de vie](docs/lifecycle.md) | Gestion des ressources, suspension, reprise et changement d’utilisateur ([#237](https://github.com/Nabouna32/PS4-Kit/issues/237)). |
| [Entrées](docs/entrees-orbis.md) et [volumes](docs/volumes.md) | Clavier facultatif et inspection des volumes sans écriture ([#234](https://github.com/Nabouna32/PS4-Kit/issues/234), [#239](https://github.com/Nabouna32/PS4-Kit/issues/239)). |
| Réseau | Options multicast IPv4 corrigées, requêtes mDNS ponctuelles et réponses unicast ([#183](https://github.com/Nabouna32/PS4-Kit/issues/183), [#233](https://github.com/Nabouna32/PS4-Kit/issues/233)). |
| [AVC](docs/videodec2.md) | Videodec2 facultatif, en-têtes unifiés, sondes A01 à A14 et copies NV12 ([#200](https://github.com/Nabouna32/PS4-Kit/issues/200), [#206](https://github.com/Nabouna32/PS4-Kit/issues/206), [#230](https://github.com/Nabouna32/PS4-Kit/issues/230)). |
| [Pixels](docs/images.md) | `pixels.h` convertit GRAY8, RGB8, RGBA8 et BGRA8 et redimensionne au plus proche voisin ([#249](https://github.com/Nabouna32/PS4-Kit/issues/249)). |
| [Audio](docs/audio.md) | `audio.h` suit les files PCM et les horloges. `mixer.h` mélange des voix mono en stéréo ([#238](https://github.com/Nabouna32/PS4-Kit/issues/238), [#251](https://github.com/Nabouna32/PS4-Kit/issues/251)). |
| [Conversion PCM](docs/audio.md) | `pcm.h` convertit les échantillons S16 et F32 dans les deux sens sans allocation ([#254](https://github.com/Nabouna32/PS4-Kit/issues/254)). |

### 🧪 Outils de qualification

- Transferts NV12 et P010, conversion GLES et niveaux SDR ([#240](https://github.com/Nabouna32/PS4-Kit/issues/240), [#243](https://github.com/Nabouna32/PS4-Kit/issues/243)).
- Comparaison CPU du mixage et liaison Audiodec isolée ([#244](https://github.com/Nabouna32/PS4-Kit/issues/244)), [ressources et annulation](docs/resource-budget.md) ([#245](https://github.com/Nabouna32/PS4-Kit/issues/245)).
- [HTTP et TLS locaux](docs/network-contract.md) ([#246](https://github.com/Nabouna32/PS4-Kit/issues/246)), [PNG, JPEG et FreeType sur PC](docs/images.md) ([#247](https://github.com/Nabouna32/PS4-Kit/issues/247)). Ces essais ne fournissent aucun codec supplémentaire dans le SDK.

[Essais à réaliser](docs/a-tester.md) · [Historique complet depuis alpha.3](https://github.com/Nabouna32/PS4-Kit/compare/v0.1.0-alpha.3...main)

La commande `runtime` reconstruit aussi `libps4kit-presenter.a` et fournit le même script `link.x` que l’export SDK.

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
