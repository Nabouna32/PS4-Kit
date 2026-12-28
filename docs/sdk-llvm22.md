# 🛠️ Produire un export PS4 Kit

> Version : 1.86 | Dernière mise à jour : 2026-12-28 22:39 (Europe/Paris)

Construire le SDK dans un dossier isolé puis contrôler sa compatibilité avant de le fournir à une application.

## ⏱️ Contrôles CMake

Chaque invocation principale de CMake contrôle tous les fichiers de l’export. Les inclusions répétées et les sous-projets `try_compile` de cette configuration utilisent la même racine et la même empreinte du manifeste. La preuve reste en mémoire pendant la configuration. Un sous-projet sans identité héritée exécute le contrôle complet.

Ne pas remplacer un export pendant une compilation. Une modification de fichier à manifeste constant sera détectée au prochain contrôle complet. Pour tester la liaison Debug et les refus sur une copie temporaire, exécuter `python3 -B toolchain/test-cmake-integrity.py "$SDK"`.

## 🔗 Compatibilité bornée du correctif wchar

#477 compare les exports complets 5b55519 (2924 fichiers) et 1bec123 (2926 fichiers) : seuls les en-têtes `include/stdint.h` et `include/wchar.h` changent, et leurs deux sources `libc-overlay` sont ajoutées. Aucun autre fichier, archive runtime, Mesa, outil, ABI ou version de zlib ne change. Les limites du compilateur wchar_t 16 bits non signé sont désormais reflétées par les deux en-têtes (65535/0). WINT_MAX/WEOF restent distincts. Les deux exports et tous les paquets historiques restent immuables.

Le [verrou de compatibilité](../toolchain/wchar-sdk-compatibility.json) épingle les identités exactes des deux exports et 69 manifestes des fournisseurs (61 initiaux #477, deux #481 et six #518), Debug/Release et UtfCpp commun ; inclut les manifestes de la paire FreeType/HarfBuzz. Il autorise uniquement cette combinaison, sans retag ni transmission implicite à d'autres versions. TLS/MHD conservent leurs identités originales : la preuve #431 b72030c→5b55519 reste nécessaire, puis cette preuve 5b55519→1bec123.

```bash
python3 -B toolchain/verify-wchar-sdk-compatibility.py "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT"
python3 -B toolchain/test-wchar-sdk-compatibility.py "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT" "$CREATE_FSELF"
```

Le premier contrôle vérifie les inventaires complets des deux exports, le delta exact et les empreintes des 69 manifestes ainsi que de tous leurs fichiers. Le second relie les paquets inchangés avec les sondes natives C/C++/CMake et vérifie les OELF, sans exécuter de programme Orbis. Il sélectionne les préfixes versionnés du verrou, jamais une bibliothèque hôte. FreeType final se teste avec `test-freetype-pair.sh`, pas avec la sonde bootstrap sans HarfBuzz.

Audit source du 28 décembre 2026 : 36 archives Debug hors fermeture TLS, 4068 références de fichiers DWARF (cinq pseudo-fichiers `<stdin>` / `NONE`), fichiers générés HarfBuzz retrouvés dans la source exacte, aucun token WCHAR_MIN/MAX/WIDTH dans les fichiers réels référencés ni les en-têtes installés. Les sept archives sources TLS ont chacune passé le contrôle SHA256. Gnulib teste les limites dans stdint.m4 lors d'une nouvelle configuration et les templates stdint peuvent les définir ; dans les objets historiques libgnutls et libunistring, les deux expressions WCHAR_MAX de mbrtowc.c (lignes 67 et 229) sont hors branches compilées. DWARF/désassemblage D/R montre le wrapper actif (lignes 112, 115, 296, 337, 347–356) appelant mbrtowc de la libc, dont les octets sont inchangés. Aucun changement de comportement compilé attribuable aux limites corrigées n'a été identifié dans ces archives exactes. Cela ne prévoit pas le résultat d'une future configuration Gnulib : requalifier tout nouveau paquet.

Vérifications : 29 groupes de sondes de liaison par profil Debug et Release réussis, notamment TLS/MHD, compression, XML/XSLT, métadonnées, réseau SMB/RTMP sans connexion, audiovisuel et sous-titres, paire FreeType/HarfBuzz et Blu-ray/DVD/UDF. Les archives sont restées inchangées. Ne pas substituer un fournisseur absent du verrou ; l'application doit encore être reconstruite et validée contre le nouvel SDK. Aucune exécution PS4 réelle, aucune preuve nouvelle de capacités matérielles ou de runtime FD.

Extension #481 : deux manifestes libplist 2.9.1 e90d2ec (D 58ca2313418ae4a0167197a04e99211a0cd1e54583463c57fdb01d2292ff05f4, R c1e6efe0b6d5e4d503d9fff39b192591a12397d6792b1904223bad72594109b5) ajoutés sans modifier les 61 entrées historiques. 53 références DWARF Debug dont un pseudo-fichier stdin ; aucun token WCHAR_MIN/MAX/WIDTH dans les fichiers réels et en-têtes publics. Reliaisons natives libplist C/C++/CMake 3/3 par profil avec SDK1bec123 et tables dynamiques vérifiées, manifestes intègres. Le paquet reste construit avec SDK5b55519 ; ne jamais retag. Total 30 groupes par profil dans la suite étendue.

Extension #518 : six manifestes de libarchive3.8.12 core bd4b102, profil LZ4 edd90d0 et fournisseur LZ4 1.12.0 9ba81d4 (D/R) ajoutés sans modifier les 63 identités précédentes. Audit DWARF Debug : 179 références chacune libarchive core/LZ4 et 11 pour LZ4, aucune non résolue, aucune utilisation des macros WCHAR/WINT concernées dans les sources/en-têtes référencés hors l'en-tête SDK modifié (référencé par libarchive). Les sources libarchive/LZ4 auditées ne contiennent aucun de ces tokens. Le delta SDK précis et les 69 manifestes ont été vérifiés, reliaisons C/C++/CMake 3/3 par profil pour chacun des trois fournisseurs, 18 OELF D/R contrôlés avec SDK1bec123 et fermeture exacte. L'option `--archives-only` de la suite ci-dessus limite les reliaisons aux trois fournisseurs, tout en vérifiant les 69 manifestes ; la suite complète comprend désormais 33 groupes par profil, les autres preuves restent celles précédemment établies. Aucun retag, aucune mutation des anciens artefacts, aucun test PS4 réel ni extraction.


## 🧩 Export additif session AVC et compatibilité bornée

Le candidat local c9cef58 issu de #538 exporte l'en-tête commun `include/ps4-kit/avc_session.hpp` des PR #525/#527. Export construit depuis le commit `c9cef5830c3964ee069d00f94a200c07f5db5f39`, manifeste SHA-256 `3c7613403c28191cb3048b694ef16b672512e534385aa51474cf69486c1eeac9`. Référence intacte 1bec123, manifeste `b2f48b4a4f3d4b1f959f5aca2445924d5a06b8fe0ce699a944384095112b52c1`. Comparaison exhaustive : 2926 fichiers identiques, un en-tête ajouté (SHA-256 `f6e2af4f0caae11d1fad250f43decc0e2040bb8fc1abe534c5baed1b006b518e`), zéro retrait/changement ; seule métadonnée modifiée : kit_commit. Toutes les archives, 19 Mesa, runtime, ABI et pilotes inchangés. Aucun retag, aucune mutation du précédent export ; le nouvel export reste un candidat local.

Le [verrou AVC](../toolchain/avc-sdk-compatibility.json) épingle ces deux manifestes et la qualification wchar antérieure (69 manifestes D/R et communs), plus 93 manifestes H/D/R de fournisseurs récents (dont XML, fmt/spdlog, PCRE2, image, audio, vidéo et SQL). [Vérifier le delta et les fichiers](../toolchain/verify-avc-sdk-compatibility.py) :

```bash
python3 -B toolchain/verify-avc-sdk-compatibility.py "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT"
toolchain/test-avc-sdk-compatibility.sh "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT" "$CREATE_FSELF" session
toolchain/test-avc-sdk-compatibility.sh "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT" "$CREATE_FSELF" debug
toolchain/test-avc-sdk-compatibility.sh "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT" "$CREATE_FSELF" release
```

Qualification WSL 28 décembre 2026 : export/verify et contrôle natif Kit RC0, hôte C++17 ASan/UBSan à partir des seuls en-têtes publics exportés (pas de mélange libc hôte/Orbis), deux OELF D/R avec exactement les six imports Videodec2 attendus. Refus du sens inverse de migration et de manifests manquants vérifiés. Reliaisons D/R de 16 groupes (118 OELF, sans reconstruction d'archives) : fmt, spdlog, PCRE2, TinyXML2/legacy, LZO, fstrcmp, FlatBuffers avec flatc exact, JPEG-turbo, WebP, LERC, libdeflate, LCMS2, libssh, MariaDB et libvpx. Chaque test sélectionne les archives explicites ; aucun appel matériel, aucun accès réseau SQL/SSH, aucune mesure de performances.

Extension #540 : trois manifestes H/D/R SoXR 0.1.3 ajoutés au verrou AVC (96 additionnels, total 165), six OELF relinkés avec le candidat c9cef58 sans mutation. Voir le [fournisseur SoXR](integration.md#-soxr-statique-013--conversion-pcm) ; la construction reste épinglée à 1bec123. Suite de reliaisons désormais 17 groupes par profil.

### 🔁 Extension des reliaisons historiques (#545)

Le même verrou AVC inclut maintenant le manifeste header-only nlohmann/json 3.12.0 (révision a691d9b, SHA-256 `bcac8c038e83080b30dd23701dd062591b89f7ef1ea7b204d67eb9d59e83576c`), soit 69 hérités + 97 additionnels = 166. La [nouvelle suite](../toolchain/test-avc-historical-compatibility.py) vérifie explicitement le delta 1bec123 → c9cef58 et tous les fichiers attestés avant d'appeler les mêmes témoins que l'ancienne qualification wchar. Les verrous historiques restent inchangés ; aucune nouvelle identité n'est attribuée aux paquets existants.

```bash
# Chaque mode est indépendant ; genisoimage explicite (1.1.11 utilisé).
python3 -B toolchain/test-avc-historical-compatibility.py "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT" "$CREATE_FSELF" debug "$GENISOIMAGE"
python3 -B toolchain/test-avc-historical-compatibility.py "$OLD_SDK" "$NEW_SDK" "$PACKAGES_ROOT" "$CREATE_FSELF" release "$GENISOIMAGE"
```

WSL le 28 décembre 2026 : **37 groupes D/R, 118 contrôles de segments OELF par profil (236 au total), tous réussis**. Sélection explicite des archives et en-têtes et témoins canoniques, notamment :
- Compression/archives : LZ4 et libarchive core/riche-LZ4, bzip2, XZ, Zstd, Brotli.
- Données et réseau : Expat, SQLite, OpenSSL, nghttp2, libxml2/XSLT, plist, pugixml, TLS (huit archives) et MHD, SMB2, RTMP.
- Image/texte/disques : dav1d, PNG, FriBidi/unibreak, FreeType/HarfBuzz, Fontconfig, libass, UtfCpp, TagLib, UDF, DVDRead/Nav, Blu-ray riche, Little CMS, Exiv2 core/riche, libcdio stat-copy (image ISO synthétique), JSON C++17/C++20/CMake.

Le [témoin historique commun](../toolchain/historical_sdk_providers.py) conserve les essais exacts ; l'ancienne qualification wchar (LZ4 et variantes libarchive) réussit encore sur 1bec123, refuse c9cef58 par son propre verrou. Le verrou AVC refuse aussi le sens inverse. Contrôle natif du Kit sur c9cef58 RC0. Le groupe LCMS2 recoupe la première suite : ne pas additionner ces résultats comme des fonctionnalités distinctes. Les archives/manifestes n'ont pas changé ; aucune reconstruction, aucun retag, aucune mutation du précédent SDK, aucune exécution sur PS4, aucun essai réseau ni lecture physique. Les consommateurs doivent encore recompiler et valider leur fermeture réelle.

### 🚧 Verrous à respecter avant nouvelle consommation

L'attestation additive établit l'identité des interfaces et archives antérieures, **pas** la qualification d'un paquet non listé ni l'autorisation de passer outre un verrou de recette.

- **Reliaisons acceptées** : les 17 groupes de la première suite et les 37 groupes historiques (LCMS2 commun) ont réellement passé leurs témoins canoniques sur c9cef58 ; les paquets conservent leurs identités d'origine. Le consommateur doit encore reconfigurer, recompiler et vérifier son produit complet sur le nouvel export.
- **Verrou SDK de test** : TIFF core/riche refuse le nouveau manifeste et n'a pas été relinké. Les anciens paquets CPython, Xiph, libopusenc (fermeture Xiph), libaom, WavPack, mpg123, SpeexDSP, libavif et le profil FFmpeg riche exigent également le manifeste 1bec123 dans leurs tests/identités. Ils restent intacts et non requalifiés pour c9cef58 ; CPython dispose désormais d’un nouveau paquet distinct [qualifié par #552](#-chemins-pyconfig-explicites-552), sans promotion du runtime applicatif. Actualiser le contrat par un lot dédié, attestant explicitement la nouvelle combinaison ou reconstruisant un paquet distinct ; ne pas modifier les paquets ni contourner leur refus.
- **Verrou SDK de construction** : les recettes LERC, libdeflate, libvpx et MariaDB ont encore une source de construction liée à 1bec123 bien que leurs archives existantes aient été relinkées avec succès. Une nouvelle construction sur c9cef58 exige une requalification de son verrou. Les autres paquets dont seuls les manifestes ont été contrôlés nécessitent les tests pertinents des consommateurs.
- Les restrictions #357 (FD Orbis) et [essais AVC](videodec2.md) restent indépendantes de cette preuve. Aucun SDK consommateur n'est promu par ce lot.

## 📦 Interfaces OpenOrbis

L’export reprend les 422 bibliothèques de liaison de lib/*.so de l’archive OpenOrbis 0.5.4 verrouillée. Une collision avec une entrée du runtime exige des octets identiques. Chaque fichier est contrôlé par le manifeste. La présence d’une interface autorise la liaison, sans garantir les signatures, les droits ou la disponibilité sur console. Les archives statiques et objets de démarrage relèvent du runtime LLVM 22 et de contrôles distincts.

[Compiler une application](profil-llvm22.md) · [Préparer Mesa](mesa-offscreen.md) · [VideoOut](mesa-native.md)

## 🔤 Limites du type wchar_t Orbis

L'ABI LLVM 22 conserve `-fshort-wchar` (16 bits non signé). Les deux en-têtes OpenOrbis 0.5.4 verrouillés `stdint.h` et `wchar.h` sont adaptés dans les copies publiques `include/` et `libc-overlay/`, selon les limites du compilateur : WCHAR_MAX=65535 et WCHAR_MIN=0. L'ancien SDK 5b55519 annonçait 4294967295. `wint_t`, WINT_MAX et WEOF restent distincts et inchangés. Aucun changement de type, d'archive ni de recette du runtime qualifié.

Le [témoin](../toolchain/test-sdk-wchar-limits.py) via `python3 -B toolchain/test-sdk-wchar-limits.py "$SDK"` vérifie les ordres d'inclusion et chemins publics, C/C++ Debug/Release, numérique et largeur UTF16. L'audit runtime libc++/libc++abi/libunwind et Mesa n'identifie aucun usage fonctionnel des macros ; les sources verrouillées de préparation restent identiques. Les anciens exports sont conservés sans retag. Les consommateurs doivent requalifier le nouvel export, notamment les branches de préprocesseur Unicode. Aucun test console.

Candidat qualifié : 16 compilations réussies, 2 926 fichiers vérifiés et 19 archives Mesa. Comparaison exhaustive avec 5b55519 : seuls les deux en-têtes publics sont différents et deux overlays sont nouveaux ; toutes les archives et autres entrées du manifeste sont strictement identiques. Contrôle complet natif et export RC0.

## 📡 Multicast IPv4

Les deux chemins publics `include` et `libc-overlay` exposent les mêmes options Orbis. Les sources verrouillées du runtime restent intactes.

| Option IPv4 | Valeur | Argument de setsockopt |
|---|---:|---|
| IP_MULTICAST_IF | 9 | struct in_addr |
| IP_MULTICAST_TTL | 10 | unsigned char |
| IP_ADD_MEMBERSHIP | 12 | struct ip_mreq |
| IP_DROP_MEMBERSHIP | 13 | struct ip_mreq |

La [sonde A08](https://github.com/Nabouna32/PS4-Kit/issues/180) a confirmé deux échanges PS4 ↔ PC avec ports automatiques et TTL 255 observé par le PC. Le choix entre plusieurs interfaces et IP_MULTICAST_LOOP restent à qualifier. Les liaisons explicites à 5353 et 55353 ont échoué avec EACCES ([#166](https://github.com/Nabouna32/PS4-Kit/issues/166)).

Pour migrer, générer un export séparé, vérifier son manifeste et recompiler les objets et dépendances qui utilisent ces macros. Les anciens objets conservent 32 et 33. Les noms Linux en conflit `IP_PKTOPTIONS`, `IP_PMTUDISC`, `IP_MTU_DISCOVER`, `IP_RECVTTL` et `IP_RECVTOS` sont absents de ces en-têtes.

## Entrées

Le [verrou du runtime](../toolchain/orbis-runtime.lock) identifie les archives LLVM 22.1.2
et OpenOrbis 0.5.4. Utiliser des chemins absolus et des sorties neuves.
Le kit conserve les licences des composants tiers.

```bash
./ps4-kit prepare --llvm-archive "$LLVM" --openorbis-archive "$OPENORBIS" --output "$RUNTIME"
./ps4-kit build-runtime "$RUNTIME"
./ps4-kit inputs --openorbis-archive "$OPENORBIS" --output "$C_INPUTS"
```

La commande `build-runtime` choisit le contrat de métadonnées des fichiers
d’Orbis pour LLVM 22, sans option graphique. Réutiliser un runtime déjà
compatible pour les itérations. Si le dossier provient d’une ancienne
disposition, préparer un nouveau chemin ; ne pas mélanger ses archives.

## 🔄 Migrer une application

PS4 Kit conserve un seul contrat de compilation. LLVM 22.1.2 utilise un `wchar_t` de 16 bits. Le champ `st_size` de `struct stat` commence à l’octet 72. [A05](https://github.com/Nabouna32/PS4-Kit/issues/168) a confirmé la taille d’un fichier par `stat`, `fstat` et la position de fin sur PS4.

1. Préparer un export dans une sortie neuve. Conserver les anciens artefacts isolés pour pouvoir revenir à leur révision.
2. Retirer les sélections de LLVM 21. Recompiler les dépendances du port et retirer les anciennes surcharges de liaison `PS4_CRT1`, `PS4_APP_LDFLAGS`, `PS4_APP_LDFLAGS_END`, `PS4_RT_LIB` et `PS4_LINK_SCRIPT` avant de passer au pilote commun.
3. Vérifier le manifeste, compiler et lier l’application dans un répertoire neuf. Mettre à jour son verrou uniquement après ses propres essais.

Le manifeste v2 impose `schema_version=2` et `name="PS4 Kit"`. Le champ `headers_lock_sha256` identifie le verrou ABI. Les sélecteurs de profil sont supprimés. Pour migrer, recréer l’export et les répertoires de compilation, puis actualiser le verrou du consommateur. Les commandes de contrôle et de comparaison refusent la v1.

## Construire et vérifier

Préparer le dossier de travail Mesa selon les guides ci-dessus. Depuis un dépôt propre,
utiliser les mêmes entrées pour la qualification graphique et l’export.

```bash
args=(--workspace "$WORK" --runtime "$RUNTIME" --c-inputs "$C_INPUTS" --openorbis-archive "$OPENORBIS")
./ps4-kit mesa --native-videoout "${args[@]}" --output "$QUALIFIED"
./ps4-kit export "${args[@]}" --qualified "$QUALIFIED" --output "$SDK"
./ps4-kit verify --output "$SDK"
./ps4-kit check "$SDK"
```

- Le contrat de `struct stat` provient du runtime/sysroot verrouillé, pas de Mesa ni d’une option d’application. Le manifeste garde l’empreinte du verrou ABI. Le contrôle [C/C++](../toolchain/test-orbis-abi.py) vérifie la taille, l’alignement et les champs publics du candidat Orbis ; il ne remplace pas un test sur console.
- Si l’arbre Mesa doit être reproduit dans un dossier de travail distinct, ajouter `--mesa-source "$MESA_SOURCE"` aux deux commandes. Sans cette option, utiliser un arbre Mesa déjà préparé et propre à la révision verrouillée. Ce choix ne modifie pas l’ABI du runtime.
- Pour remplacer la sonde EGL intégrée, passer `--probe /chemin/main.c` à `mesa`. La preuve enregistre l’empreinte du fichier.
- Pour reconstruire les objets du runtime séparément, utiliser `./ps4-kit runtime --sdk "$SDK" --output "$OUT"`. Lier ensuite `$OUT/lib/libps4kit-presenter.a` à la place de l’archive de l’export pour utiliser les modifications VideoOut. Une modification des wrappers exige un nouvel export complet.
- Le fichier `link.x` de l’export aligne le segment TLS sur 32 octets. Avec un runtime reconstruit séparément, utiliser `$OUT/link.x` avec les objets de ce même dossier.

## 🗜️ zlib 1.4 : fournisseur unique du SDK

Le [verrou Mesa](../gpu/orbis-mesa.lock.json) fixe la version de zlib, archive et signature amont, notice et hashes de l'archive Orbis et des deux en-têtes. La [recette unique](../gpu/prepare-orbis-stat72.sh) prépare cette archive statique. Le PC de qualification et le PC exporté dérivent la version du verrou ; ni seconde bibliothèque publique ni substitution par zlib hôte. Aucun ancien SDK n'est modifié.

Les zlib 1.3 et 1.4 compilées pour Orbis exposent respectivement 104 et 113 symboles externes : tous les symboles anciens sont conservés. Comparaison des layouts C cible : z_stream 112, gz_header 80 et z_off_t 8 octets, alignements et offsets identiques. Cette compatibilité de liaison n'implique pas que les paquets déjà verrouillés sur l'ancienne archive deviennent interchangeables.

Le [témoin](../toolchain/test-zlib-sdk.sh) teste sur hôte C/C++/CMake la compression historique et les API _z, CRC, gzip seek/relecture de données synthétiques ; en Debug et Release il lie et convertit le même code en OELF sans exécution cible. Le générateur d'export vérifie la fermeture Mesa reconstruite. La validation matérielle reste ⚪.

### 🔄 Migration coordonnée des consommateurs

Vérifier le manifeste du nouveau SDK ; garder son chemin immuable. Requalifier OpenSSL et libxml2 en premier, puis libxslt/libbluray, libcurl/FFmpeg/librtmp, CPython et le profil typographique riche. Les paquets existants dans les sections ci-dessous décrivent leurs versions réellement qualifiées (1.3 cible, 1.3.1 hôte le cas échéant), pas une déclaration de compatibilité avec 1.4. Exiger les nouveaux hashes de chaque fermeture et métadonnée PC/CMake, reconstruire uniquement les fournisseurs concernés. Ne jamais substituer le nouveau libz.a à l'ancien dans un SDK ou retagger une preuve. Changer le verrou de l'application uniquement après compilation et vérification de toute sa fermeture. Revenir au chemin SDK et aux paquets précédents en cas d'échec. Pas de promotion automatique.

## Déclarations libc pour les consommateurs

L’export ajoute les déclarations BSD de `getprogname` et `strnstr` aux
en-têtes C du SDK. Elles désignent des symboles existants du fournisseur
libc Orbis : aucun runtime ni mécanisme de chargement ne change. Les
déclarations propres à l’export sont versionnées dans
[`toolchain/sdk-libc-overlay`](../toolchain/sdk-libc-overlay), sans modifier
les arbres d’en-têtes verrouillés qui ont servi aux preuves historiques.
L’export refuse un conflit avec un chemin déjà fourni par le runtime et
enregistre les nouveaux fichiers dans le manifeste. Le lien ne constitue
pas une preuve d’exécution sur console.

## Manipuler des plans NV12 linéaires

L’export LLVM 22 contient les [en-têtes NV12](nv12.md) pour mesurer et
copier des plans déjà accessibles au CPU. Ils ne nécessitent aucune API
graphique supplémentaire et ne chargent aucun décodeur.

## Compiler avec Autoconf

L’export LLVM 22 fournit `ps4-kit-cc` et `ps4-kit-c++` pour les
consommateurs qui ne passent pas par le fichier CMake. Les deux commandes
utilisent les en-têtes et le runtime de leur propre SDK, avec
`wchar_t` de 16 bits. CMake conserve le même profil. Les deux points d’entrée acceptent un lien
avec `-Werror` sans masquer les avertissements de Clang.

```bash
"$SDK/bin/ps4-kit-cc" --verify-sdk
CC="$SDK/bin/ps4-kit-cc" CXX="$SDK/bin/ps4-kit-c++" \
  PKG_CONFIG="$SDK/bin/ps4-kit-pkg-config" \
  ./configure --build="$(gcc -dumpmachine)" --host=x86_64-pc-freebsd12 \
  --disable-shared --enable-static
```

Pour un fichier source sans extension standard, `-x c` ou `-x c++`
s’applique aux entrées fournies par l’application. Le pilote rétablit
ensuite la détection automatique pour ses propres objets de démarrage.

Selon le projet, ajouter ses options propres et lier explicitement ses
bibliothèques. La commande lie un exécutable Orbis ; elle ne le lance pas
et ne prépare ni paquet ni déploiement. Elle refuse les bibliothèques
partagées, les liens relogeables et les fichiers de réponse plutôt que de
créer un artefact factice.

## Vérifier un export contre un verrou consommateur

La commande `./ps4-kit verify --output /chemin/vers/export` accepte
les options `--expect-manifest-sha256` et `--expect-kit-commit`. Les valeurs attendues
proviennent du verrou d’une application, pas de l’export qu’on veut
contrôler. Le contrat de fichiers est vérifié même sans ces options. Un contrôle d’intégrité ne remplace pas une signature.

## Comparer deux exports vérifiés

```bash
./ps4-kit diff /chemin/vers/reference /chemin/vers/candidat
```

La commande vérifie le contenu et l’inventaire des deux exports avant
d’indiquer les fichiers ajoutés, retirés, modifiés et les métadonnées
qui changent. La sortie JSON distingue contenu et caractère exécutable.
Une différence limitée à une archive est utile pour cibler la
qualification ; elle n’autorise pas à elle seule une réutilisation
de cache, ne prouve pas une compatibilité ABI et ne signe pas l’export.

## 🧩 En-têtes Orbis autonomes

Depuis #209, la recette ajoute les inclusions standard manquantes de Net, Http, Ssl, Keyboard, CommonDialog, ImeDialog et MsgDialog dans le seul export. Le [registre OpenOrbis 0.5.4](../toolchain/orbis-includes.json) fixe les empreintes des fichiers avant adaptation. Une différence arrête la construction. Le SDK conserve les déclarations originales. Un ancien export doit être reconstruit.

La compilation isolée ne démontre ni présence de bibliothèque ni droit d’accès. Les cas Usbd (libusb.h) et Font/FontFt (types manquants) restent suivis dans #216 et #225. Les autres en-têtes hérités hors sélection gardent les limites de [l’inventaire historique](capacites-orbis.md).

## 🎨 Compléments OpenOrbis 0.5.4

L’export local inclut les en-têtes SDL2 2.0.9, SDL2_image, FreeType 2.5.1 et stb, ainsi que les trois archives SDL. Les déclarations FreeType de cette distribution passent par `proto-include.h` et la liaison par `-lSceFreeType`. Voir le [test C et C++](../toolchain/test-openorbis-media.c) et les options de [liaison](../toolchain/check-runtime.sh). La compilation ne qualifie ni l’affichage ni les décodeurs sur console. Vérifier les licences et la sécurité des versions avant toute redistribution.

Les archives crypt, resolv, rt, util et xnet sont vides en amont. Elles permettent les options de liaison historiques sans fournir de nouveau symbole. Conserver le démarrage, libc++ et les objets LLVM 22 du Kit. Ne pas injecter les anciens en-têtes C++ et libc++experimental dans ce runtime. Les exécutables hôtes, modèles et données de tests amont restent dans l’archive source.

### 🔍 Inventaire de la distribution

Le [tableau des 2 595 fichiers](evidence/openorbis-0.5.4.tsv) distingue les fichiers identiques, les chemins dont le contenu diffère et les composants hors export. Le tableau couvre le sens OpenOrbis vers PS4 Kit. Une différence de contenu ne prouve ni équivalence ni perte de fonction. Le Kit adapte notamment les interfaces réseau, vidéo et graphiques. Les 53 anciens fichiers C++, six objets de démarrage et libc++experimental restent exclus. Les 379 annexes stb comprennent les tests, données et documents amont.

Les exclusions sont qualifiées par famille : samples/ contient les exemples, src/ les sources et modèles amont, bin/ les outils hôtes, extra/ les installateurs et modèles de projets, docs/ la documentation amont, scripts/ les outils de construction, tests/ les tests et build/ les recettes de distribution. Ils ne sont pas des interfaces de liaison à copier dans le SDK. Les fichiers racine de documentation et de distribution restent dans l’archive. Les annexes stb et les anciens éléments du runtime C++ sont classés séparément. Une nouvelle famille absente du manifeste et non qualifiée provoque une erreur, notamment une bibliothèque manquante sous lib/ ; elle doit être examinée avant modification de l’inventaire.

Chaque export compare les chemins et les états à ce tableau avant de produire le manifeste. Une suppression, un ajout amont ou un changement de catégorie interrompt la production. Une évolution volontaire exige une revue du tableau dans la même PR. Le contrôle ne mesure pas les fonctions disponibles sur console et ne détecte pas à lui seul un changement entre deux adaptations déjà classées différentes.

Après vérification de l’export, reproduire le tableau et vérifier les écarts avec les commandes suivantes.

```bash
./ps4-kit verify --output "$SDK"
python3 -B toolchain/inventory-openorbis.py "$OPENORBIS" "$SDK" | diff -u docs/evidence/openorbis-0.5.4.tsv -
```

### 🔧 Migrer les anciens usages C++

L’archive OpenOrbis 0.5.4 `libc++experimental.a` contient uniquement `memory_resource.cpp.o`. Retirer `-lc++experimental` et recompiler tous les objets appelants avec `ps4-kit-c++`. Les symboles de `std::experimental` n’ont pas la même ABI que les symboles standard. Le [consommateur de référence](../toolchain/test-standard-cxx.cpp) illustre la migration.

| Ancien usage | Dans le Kit | Minimum |
|---|---|---|
| experimental/memory_resource et conteneurs PMR | `<memory_resource>`, en-têtes des conteneurs et `std::pmr` | C++17 |
| experimental/filesystem | `<filesystem>` et `std::filesystem` | C++17 |
| experimental/functional et experimental/algorithm | `<functional>`, `<algorithm>`, recherche standard et Boyer-Moore | C++17 |
| experimental/coroutine | `<coroutine>` et types dans `std` | C++20 |

Les deux normes passent par la même chaîne LLVM. Les tests exécutent le consommateur sur hôte et vérifient la liaison Orbis Debug et Release. Ils ne certifient pas le comportement sur console. L’ancienne bibliothèque C++ et les anciens objets de démarrage ne sont pas liés. Les en-têtes internes et adaptations destinées à d’autres systèmes ne constituent pas une API applicative. Le démarrage de modules dynamiques via `crtlib.o` reste distinct du démarrage des exécutables et n’est pas pris en charge par ce pilote.

## 🧪 Vérifier chaque bibliothèque de liaison

Avec LLVM 22.1.2, GNU readelf et create-fself (révision f2da6229684ce320f673c06fceac9c218f621788) dans le PATH, lancer depuis la racine du dépôt les commandes suivantes.

```bash
./ps4-kit check-interfaces "$SDK" --jobs 4 > interfaces.tsv
diff -u docs/evidence/llvm22-interface-links.tsv interfaces.tsv
```

Le [relevé par bibliothèque](evidence/llvm22-interface-links.tsv) couvre l’export 9bb7939. Pour chaque bibliothèque, un symbole témoin est référencé sans appel en Debug et Release. Le contrôle vérifie la provenance dans la trace du lieur, la dépendance ELF, le symbole importé, la création de l’eboot et le nom de bibliothèque après conversion. Seul l’export fournit les bibliothèques au pilote et au convertisseur. Les outils hôtes et les ressources de création du PKG restent séparés.

Ces 844 contrôles ne valident ni chaque fonction, ni les permissions ou modules disponibles au lancement sur PS4. Certaines interfaces correspondent à des métadonnées. Le test multimédia couvre séparément les archives SDL et les en-têtes stb. La sonde USB et la sonde vidéo utilisent aussi l’export pour la résolution des bibliothèques par create-fself.


## 🖼️ SDL2_image facultatif

Le Kit conserve SDL2 2.0.9 dans son export. SDL2_image 2.8.12 déclare SDL 2.0.9 comme version minimale ; cette révision peut donc être construite à côté du Kit sans remplacer son SDL ni modifier le sysroot. L’archive officielle et l’empreinte de sa licence sont verrouillées dans [`toolchain/image.lock.json`](../toolchain/image.lock.json).


La cible statique facultative `PS4Kit::SDL2_image` est préparée à partir de l’archive vérifiée. Elle active BMP, GIF, JPEG, LBM, PCX, PNG, PNM, QOI, SVG, TGA, XCF, XPM et XV. JPEG et PNG utilisent le backend stb fourni dans la source. Le WebP est facultatif. AVIF, JPEG XL et TIFF restent désactivés dans cette recette : leurs dépendances externes ne sont pas intégrées. Le [fournisseur AVIF autonome](#-libavif-statique-142--image-av1) est qualifié ; son raccord à SDL2_image reste distinct. Les unités sources de ces backends restent présentes uniquement pour fournir les fonctions de repli requises par SDL_image.

Exemple CMake :

```cmake
include("/chemin/vers/ps4-kit/toolchain/PS4KitImage.cmake")
add_executable(app main.c)
target_link_libraries(app PRIVATE PS4Kit::SDL2_image)
```

Configurer l’application avec `SDL_IMAGE_ARCHIVE=/chemin/vers/SDL2_image-2.8.12.tar.gz` et le toolchain du Kit. La recette vérifie les empreintes, extrait uniquement les sources nécessaires dans le répertoire de build, préserve la notice et refuse une destination altérée. La bibliothèque n’est pas ajoutée à l’export SDK ni au manifeste global.

Pour reproduire la qualification de liaison :

```bash
PATH="/chemin/vers/host-tools/bin:$PATH" \
  bash toolchain/test-image.sh "$SDK" "$SDL_IMAGE_ARCHIVE"
```

Le contrôle construit et convertit des sondes C et C++ en Debug et Release, vérifie le symbole PNG, le cache Ninja, la notice, les segments OELF et le refus d’une archive dont l’empreinte diffère. Il ne lance pas l’application et ne valide pas le décodage sur PS4. La compatibilité d’exécution reste à cocher dans la campagne matérielle du consommateur.

Les [sondes C et C++](../samples/image/probe.h) chargent un PNG et un JPEG en mémoire.
Elles attendent un pixel rouge opaque puis un vert d’alpha 128, et rejettent
la signature seule. Le JPEG de 1 × 1 pixel doit restituer le triplet RVB (32, 115, 206) à trois niveaux près par canal, avec un alpha de 255. Interpréter le code de sortie lors d’une exécution autorisée.

| Code | Résultat |
|---|---|
| 0 | Tous les contrôles de la sonde ont réussi |
| 1 ou 2 | Version inattendue ou échec d’initialisation PNG/JPEG |
| 3 ou 8 | Création du flux mémoire impossible |
| 4 ou 5 | Échec de décodage ou dimensions différentes de 2 × 1 |
| 6 ou 7 | Échec de conversion RGBA ou pixels incorrects |
| 9 | Signature tronquée acceptée |
| 10 ou 11 | Création du flux JPEG ou décodage impossible |
| 12 ou 13 | Dimensions JPEG incorrectes ou conversion impossible |
| 14 | Écart de couleur JPEG excessif ou alpha incorrect |
| 15 ou 16 | Initialisation WebP ou création du flux impossible |
| 17 ou 18 | Décodage WebP en échec, dimensions ou pixels incorrects |

Reporter les résultats dans la [grille PS4](a-tester.md). Le chargement depuis un fichier reste un essai distinct.

## 🔤 FreeType 2.15.0 facultatif

La cible statique `PS4Kit::FreeType` charge les polices et produit des glyphes
en mémoire. Elle conserve les en-têtes et archives dans le dossier du build.
Choisir cette cible ou la voie historique SceFreeType pour un même exécutable.
Ne pas mélanger les deux jeux d’en-têtes.

Télécharger [l’archive officielle](https://download.savannah.gnu.org/releases/freetype/freetype-2.15.0.tar.xz)
indiquée dans le [verrou](../toolchain/freetype.lock.json). Passer
`-DFREETYPE_ARCHIVE=/chemin/freetype-2.15.0.tar.xz` à CMake avec la toolchain
du Kit. La préparation vérifie les empreintes et refuse un cache modifié.

```cmake
include("/chemin/vers/ps4-kit/toolchain/PS4KitFreeType.cmake")
add_executable(app main.c)
target_link_libraries(app PRIVATE PS4Kit::FreeType)
```

Le profil par défaut autonome utilise les modules portables de FreeType et le zlib embarqué.
Elle ne cherche aucune bibliothèque système externe. HarfBuzz, Brotli,
bzip2 et libpng externes sont absents. SDL2_ttf 2.24.0 demande SDL 2.0.10
au minimum, alors que le SDK conserve SDL 2.0.9.

### 📦 Fournisseur précompilé relocalisable

[Export FreeType](../toolchain/build-freetype-package.sh) ajouté sans deuxième recette : le paquet utilise exactement PS4Kit::FreeType et prepare-freetype.py précédents, puis installe archive, en-têtes et notices. Source conforme au verrou 2.15.0, signature officielle .sig vérifiée (VALIDSIG E30674707856409FF1948010BE6C3AAC63AD8E3F Werner Lemberg, clé publique publiée et identité annoncée par la release). Licence FreeType (FTL) ou GPLv2 selon choix applicable ; notices complémentaires conservées, aucune police redistribuée.

Le zlib 1.3.1 intégré à FreeType reste interne (symboles inflate locaux vérifiés, aucune définition publique concurrente), sans remplacer par le zlib 1.3 du SDK plus ancien. Le profil existant ne compile pas les fournisseurs externes PNG, Brotli, bzip2 ou HarfBuzz ; les compléter séparément après qualification, ne pas annoncer glyphes couleur ou WOFF2 non démontrés. Version de release/API 2.15.0 ; version pkg-config officielle libtool 26.7.20 (current:revision:age 26:7:20), non confondues.

```bash
./toolchain/build-freetype-package.sh "$MODE" "$SDK" "$FREETYPE_ARCHIVE" "$OUTPUT"
./toolchain/test-freetype-package.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" "$DEJAVU_FONT"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs freetype2
```

```cmake
find_package(Freetype 2.15.0 EXACT CONFIG REQUIRED PATHS "${FREETYPE_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE Freetype::Freetype)
# Alias PS4Kit::FreeType disponible, ne pas mélanger source et paquet.
```

Consommation hôte C/C++/CMake 3/3 : bibliothèque 2.15.0 effective, famille DejaVu Sans, PostScript DejaVuSans, glyphes « A » et « é », bitmap rendu via sonde canonique. Police système libre autorisée DejaVu Sans (SHA-256 b4c632e3cdf9acc7f28758fb5a323c8524d7fc6660d46904d9b6cbe2809c419c, notice distribution vérifiée, aucun fichier de police commité). D/R compilés, six OELF puis six depuis préfixes relocalisés 117 fichiers chacun ; PC/CMake et manifeste contrôlés. Aucun test PS4 réel, préfixes optionnels distincts du SDK actif.

### 🧩 Paire finale riche FreeType 2.15.0 / HarfBuzz 15.2.0

#425 réutilise la recette FreeType existante, active USE_HARFBUZZ seul (jamais USE_HARFBUZZ_DYNAMIC). Le paquet HarfBuzz attesté est réutilisé sans recompilation : en-têtes FT normalisés identiques et dépendances exactes. Seule l'archive FreeType finale est liée ; aucune archive FT bootstrap au runtime. L'ancien profil autonome reste inchangé.

```bash
./toolchain/build-freetype-package.sh "$MODE" "$SDK" "$FREETYPE_ARCHIVE" "$OUTPUT" rich-final \
  "$ZLIB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX" "$HB_PREFIX"
./toolchain/test-freetype-pair.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$HB_PREFIX" \
  "$ZLIB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX" "$CREATE_FSELF"
# En mode host, ajouter TTF, WOFF2 et COLOR_TTF autorisés.
```

Pour transporter la paire, copier les préfixes attestés sous deux répertoires voisins `freetype` et `harfbuzz` (sans aucun fichier bootstrap FT), vérifier leurs deux inventaires, puis produire le manifeste externe `sha256sum freetype/share/freetype-artifacts.sha256 harfbuzz/share/harfbuzz-artifacts.sha256 > pair.sha256`. L'identité de HB est liée au manifeste FT, sans digest circulaire. Le profil de provenance HB reste ft-bootstrap-build mais son archive est qualifiée dans la paire finale.

CMake : fixer `FREETYPE_FEATURE_PROFILE=rich-final`, `FREETYPE_HARFBUZZ_ROOT` vers la racine HB exacte, et les quatre racines FT de dépendances externes ; importer `Freetype 2.15.0 EXACT CONFIG` depuis **le préfixe FT final**. Les cibles Freetype::Freetype et harfbuzz::harfbuzz forment un cycle STATIC que CMake répète ; harfbuzz::vector, ::raster, ::subset sont également disponibles. `find_package(harfbuzz 15.2.0 EXACT CONFIG)` désigne lui aussi le préfixe FT final, et non le config intermédiaire HB. La cible source PS4Kit::FreeType ferme également le cycle. Avec pkg-config, liste fermée de tous les préfixes exacts et lien groupé `-Wl,--start-group $(pkg-config --static --libs freetype2 harfbuzz-vector harfbuzz-raster harfbuzz-subset) -Wl,--end-group` ; résoudre -lz vers l'archive zlib exacte, pas de fournisseur concurrent.

Hôte : trois témoins C/C++/CMake 9/9 puis 9 relocalisés : CRC glyphes compressés 09ad9e9b, CBDT couleur dffe3d3e ; shaping/vector/raster/subset identiques au témoin intermédiaire ; auto-hint FreeType réel avec wrap de hb_shape (55 appels depuis FT, bitmap non vide). D/R 18 OELF puis 18 depuis la paire relocalisée ; trace exacte des archives réellement chargées. Cible source CMake hôte et D/R validée, archives reconstruites bit-identiques, deux OELF supplémentaires ; aucun test console.

182 fichiers attestés par profil (123 FT + 59 HB) ; manifestes de paire H 014ed49dff7b472b406aa32a8cfff87aaceb099166c48f892725163a5faff118, D 7096ce4ab08d1f0fe0dd93bce40fe9f5db104f2688f73808f30c43d1621b6be5, R 6e2176060c02eaac1bb503952b80deecd769389f794f82b69430996fe08cdb9a. Fontconfig final et intégration des consommateurs restent à qualifier (#389).

### 🔤 HarfBuzz 15.2.0 : étape intermédiaire du profil typographique riche

Sources officielles 15.2.0 et Meson 1.12.1 verrouillées ; quatre archives statiques (core, vector, raster CPU, subset) avec FreeType backend, PNG et zlib actifs. GPU, ICU, Graphite, Fontations/Rust, Cairo, GLib, outils et autres modules non qualifiés désactivés explicitement. Les fichiers PC amont sont normalisés : versions exactes, chemins relatifs et disposition lib/pkgconfig identique H/D/R. CMake n'expose que les quatre archives installées (pas de cible ICU inexistante).

```bash
./toolchain/build-harfbuzz.sh "$MODE" "$SDK" "$HARFBUZZ_ARCHIVE" "$MESON_SCRIPT" "$FT_BOOTSTRAP" "$ZLIB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX" "$OUTPUT"
./toolchain/package-harfbuzz.sh "$MODE" "$OUTPUT" "$FT_BOOTSTRAP" "$ZLIB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX"
./toolchain/test-harfbuzz.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$FT_BOOTSTRAP" "$ZLIB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX" "$CREATE_FSELF"
# Ajouter une police DejaVu Sans autorisée en dernier argument pour MODE=host.
```

Hôte C/C++/CMake 3/3 deux fois (préfixe initial et relocalisé) : texte latin office 4 glyphes, arabe 3 glyphes et clusters directionnels, SVG 310 octets, PDF 608 octets, raster A8 22×24 et 232 pixels non nuls, peinture BGRA32 et aller-retour PNG 458 octets pixel exact, sous-ensemble 2 glyphes avec exclusions vérifiées. Police DejaVu Sans SHA b4c632e3cdf9acc7f28758fb5a323c8524d7fc6660d46904d9b6cbe2809c419c, notice locale, aucune police committée. D/R six OELF puis six depuis préfixes relocalisés, dix archives de provenance exacte. 59 fichiers par profil ; manifestes H 64121122999b9a0977d26a1a7c5dfef5c1836915d518b0ee0f0df36310784991, D f41c20a8622afe973a393e63505550605ff8de1c1373bb66c168c311b8d5c5e5, R 36ddbdf9c55a7616e7998c5cbb7ef19cbb64f31b67c13b456ef0d22af62084ec. Notices Old MIT et ms-use conservées.

> [!WARNING]
> Intermédiaire de compilation uniquement : `HARFBUZZ_ALLOW_BOOTSTRAP=TRUE` et `FREETYPE_FEATURE_PROFILE=rich-bootstrap` requis pour import CMake. Identité SHA du manifeste Bootstrap et empreinte normalisée de tous les headers FreeType (seule macro USE_HARFBUZZ normalisée) attestées. Le futur couple final devra lier FreeType avec HarfBuzz activé, sans conserver l'archive bootstrap, et vérifier la fermeture statique cyclique H/D/R. Aucune exécution PS4 réelle ni promotion applicative.

### 🔁 Profil riche intermédiaire : bootstrap sans HarfBuzz

#418 réutilise la même liste de sources et le même verrou FreeType. `prepare-freetype.py` produit le header ftoption.h du profil explicite `rich-bootstrap` : macros SYSTEM_ZLIB, USE_BZIP2, USE_PNG, USE_BROTLI activées, HarfBuzz toujours désactivé. Zlib 1.4 unique du SDK (hôte source 1.4), BZip2/PNG/Brotli statiques exacts, aucune zlib embarquée concurrente. Le profil autonome par défaut reste inchangé. Le bootstrap casse le cycle de compilation HarfBuzz/FreeType ; il ne constitue pas un runtime applicatif final. CMake refuse son import sans choix explicite `FREETYPE_FEATURE_PROFILE=rich-bootstrap`. Ne pas substituer au fournisseur final.

```bash
./toolchain/build-freetype-package.sh "$MODE" "$SDK" "$FREETYPE_ARCHIVE" "$OUTPUT" rich-bootstrap \
  "$ZLIB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX"
# Hôte : ajouter les trois polices de test libres explicitement sélectionnées.
./toolchain/test-freetype-rich.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$ZLIB_PREFIX" "$BZIP2_PREFIX" \
  "$PNG_PREFIX" "$BROTLI_PREFIX" "$CREATE_FSELF" rich-bootstrap "${FONT_ARGS[@]}"
```

Hôte C/C++/CMake 3/3 : DejaVu Sans TTF, gzip et bzip2 via API flux explicites, WOFF2 produit avec woff2 officiel Ubuntu 1.0.2-3, glyphes « é » identiques (CRC 09ad9e9b). TTF SHA b4c632e3cdf9acc7f28758fb5a323c8524d7fc6660d46904d9b6cbe2809c419c, WOFF2 fd9c68bfc8c99fe7b99dc462f3c304a694afc90aa25dadb6ba78b2aa5f705c74. Noto Color Emoji 2.051 (Ubuntu, SIL OFL 1.1), TTF SHA 9fd0a3d0ce84d77e3185dfbae77bd1abf3926aa49a032e354d076c4f17151f10 : glyphe U+1F600 CBDT/PNG BGRA 136×128, couleur/alpha présents CRC dffe3d3e. Notices de polices conservées localement, aucun fichier de police commité. D/R six OELF puis six depuis préfixes bootstrap relocalisés, six archives exactes et options publiques cohérentes. 120 fichiers par profil ; manifestes H 0c911245d723fe6b911e551ee364c082430b7781ac5a48b937d5224e27b68d8a, D 9791f3069f1c8af1e76b3075b7ca2422f75ac4a24bb30e3580b424bdfe6b7a2f, R bc2c1c8816948d44a7ff4aafc3dd9398bf900ea0d8df7459a0351b7a40da37d4. Aucun test PS4 réel, étape HarfBuzz/final à suivre.

### 🧪 Qualification

Prévoir une police locale autorisée contenant le caractère « é », par
exemple DejaVu Sans. Aucune police n’est fournie dans le dépôt.

```bash
PATH="/chemin/vers/host-tools/bin:$PATH" \
  bash toolchain/test-freetype.sh "$SDK" "$FREETYPE_ARCHIVE" "$FONT"
```

Le contrôle exécute les deux sondes sur l’hôte et vérifie le refus d’une
police invalide. Il compile et convertit les deux consommateurs pour Orbis
en Debug et Release. Suivre la [grille PS4](a-tester.md) pour l’exécution
sur console. Le test vérifie la production d’un bitmap, sans affichage.

| Code | Signification |
|---|---|
| 0 | Glyphe « é » rendu à 32 pixels |
| 1 | Initialisation impossible |
| 2 | Police absente ou invalide |
| 3 | Taille indisponible ou caractère manquant |
| 4 | Chargement ou rendu en échec |
| 5 | Bitmap vide |

### 📜 Notices

Les notices sont copiées sous `licenses/freetype`. Consulter `LICENSE.TXT`,
les conditions de la licence choisie et les droits de la police avant
redistribution. Pour la voie FTL, conserver la mention du projet.

Portions of this software are copyright © 2026 The FreeType Project
(https://freetype.org). All rights reserved.

## 🌐 WebP 1.6.0 facultatif

Télécharger [l’archive officielle](https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz)
du [verrou WebP](../toolchain/webp.lock.json). Ajouter
`-DWEBP_ARCHIVE=/chemin/libwebp-1.6.0.tar.gz` à la configuration SDL2_image
pour activer son chargeur WebP. Pour le retirer d’un cache existant, passer
`-U WEBP_ARCHIVE` à CMake. Sans ce paramètre dans le cache, la construction
de SDL2_image ne requiert aucune archive WebP.

Pour appeler directement le décodeur et le démultiplexeur sans SDL,
utiliser la même option et la cible statique suivante.

```cmake
include("/chemin/vers/ps4-kit/toolchain/PS4KitWebP.cmake")
target_link_libraries(app PRIVATE PS4Kit::WebP)
```

Utiliser les en-têtes `webp/decode.h` et `webp/demux.h`. La recette ne lie
ni encodeur ni multiplexeur. Les notices sont sous `licenses/webp`.
Le sysroot reste inchangé.

```bash
PATH="/chemin/vers/host-tools/bin:$PATH" \
  bash toolchain/test-image.sh "$SDK" "$SDL_IMAGE_ARCHIVE" "$WEBP_ARCHIVE"
```

La commande vérifie la liaison et les segments OELF, sans exécuter les sondes.
Les sondes activées contrôlent aussi les deux pixels opaques d’un WebP sans
perte de 2 × 1. Le rendu animé et les fichiers avec perte restent à qualifier.
Sur SDL 2.0.9, le chargeur utilise le nom historique BGR888 pour le format
XBGR8888 équivalent. Cette adaptation est limitée au fichier IMG_webp.c.

## 🗜️ liblzma statique (XZ Utils 5.8.5)

La [recette liblzma](../toolchain/build-liblzma.sh) fournit une bibliothèque de compression générale XZ/LZMA statique, sans outils en ligne de commande. L'[archive officielle signée](https://github.com/tukaani-project/xz/releases/tag/v5.8.5) et la notice 0BSD de la bibliothèque sont épinglées par SHA-256 ; la signature est vérifiée avec la clé publiée par le projet (empreinte 3690C240CE51B4670D30AD1C38EE757D69184620). La version comporte notamment les corrections LZMA2, BCJ x86 et encodeur multithread amont. La recette CMake/Ninja impose les threads POSIX, sans repli silencieux, et n'installe ni outils XZ, ni scripts, ni documentation amont.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM 22, pkg-config et l'archive verrouillée. Construire un préfixe par profil host/debug/release, dans une sortie neuve ; aucun téléchargement ni modification du SDK n'est effectué.

```bash
./toolchain/build-liblzma.sh "$MODE" "$SDK" "$XZ_ARCHIVE" "$OUTPUT"
./toolchain/test-liblzma.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags liblzma
pkg-config --static --libs liblzma
```

Le préfixe contient `lib/liblzma.a`, ses en-têtes, la notice 0BSD, un manifeste SHA-256, le profil et l'identité de la source. Il fournit également la configuration CMake importée amont, avec `liblzma::liblzma` et `LibLZMA::LibLZMA` (dépendance Threads explicite). En consommateur CMake Orbis, sélectionner la racine exacte, sans rechercher une bibliothèque du système hôte :

```cmake
find_package(liblzma 5.8.5 EXACT CONFIG REQUIRED
             PATHS "${XZ_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE liblzma::liblzma)
```

Ne pas mélanger de profils, remplacer ou dupliquer la recette par application. Copier le préfixe qualifié dans un emplacement versionné et relancer son contrôle ; le SDK exporté demeure intact. Pour toute distribution, conserver la notice et respecter les licences des composants effectivement distribués (la bibliothèque est 0BSD, l'archive source complète comporte d'autres licences).

### 🧪 Qualification

Sur WSL le 27 décembre 2026, trois builds (hôte, Orbis Debug et Release) ont réussi avec le SDK Kit b72030c (LLVM 22.1.2). Trois exécutions hôte (C, C++ et CMake) ont vérifié versions, compression/décompression CRC64, égalité d'octets, refus d'un flux tronqué ou corrompu, limite mémoire, allocation refusée et deux réinitialisations successives de l'encodeur et du décodeur multithread. En Orbis, le témoin est lié en C/C++ et par cible CMake, six OELF conformes ; mêmes contrôles après copie du préfixe permanent. Cette preuve ne qualifie pas encore l'exécution des threads, les performances ou la compatibilité console. Voir la [grille permanente](a-tester.md).

## 🗜️ Zstandard statique 1.6.0

La [recette Zstandard](../toolchain/build-zstd.sh) fournit une bibliothèque de compression générale, avec compression, décompression, dictionnaires et threads POSIX. L'[archive officielle](https://github.com/meta/zstd/releases/tag/v1.6.0) (23 novembre 2026) et la notice BSD-3-Clause sont épinglées par SHA-256. Signature détachée vérifiée avec la clé de publication 4EF4AC63455FC9F4545D9B7DEF8FE99528B52FFD (confiance locale non certifiée ; empreinte contrôlée par une référence historique indépendante). Seule la bibliothèque et ses en-têtes sont installés, sans CLI/contrib ni tests amont ; choix BSD selon la double licence BSD/GPLv2. Formats expérimentaux anciens (legacy) non activés.

Le contrat ELF amont prévoit quatre symboles de traces faibles optionnels `ZSTD_trace_*`. Le premier consommateur Orbis lié en ELF était refusé par create-fself, qui exige un fournisseur pour ces imports. La recette fixe explicitement `ZSTD_TRACE=0` sur Orbis, sans introduire de stub ni modifier l'API de compression, et vérifie que l'archive ne réfère plus à ces symboles. Aucun point de trace fictif ni repli silencieux.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM 22, pkg-config et l'archive verrouillée. Construire un préfixe par profil host/debug/release, dans une sortie neuve.

```bash
./toolchain/build-zstd.sh "$MODE" "$SDK" "$ZSTD_ARCHIVE" "$OUTPUT"
./toolchain/test-zstd.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags libzstd
pkg-config --static --libs libzstd
```

Le préfixe contient `lib/libzstd.a`, ses en-têtes, notice BSD, source, profil, inventaire SHA-256, configuration pkg-config relative et cibles CMake importées avec dépendance Threads. Il est relocalisable après qualification ; ne pas mêler profils, SDK actif ou bibliothèque hôte.

```cmake
find_package(zstd 1.6.0 EXACT CONFIG REQUIRED
             PATHS "${ZSTD_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE zstd::libzstd_static)
```

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte et Orbis Debug/Release construits avec SDK b72030c (LLVM 22.1.2). Trois exécutions hôte (C/C++/CMake) vérifient le numéro de version, égalité d'octets compressés/décompressés, défaut de capacité, entrée tronquée, streaming avec deux workers, checksum corrompu et dictionnaire entraîné (identité et refus sans dictionnaire). Six OELF C/C++/CMake des profils cibles sont conformes après correction des traces, puis six depuis préfixes relocalisés. Trace -Wl,-t et `pkg-config --path` vérifient le fournisseur réel. L'exécution sur PS4 et l'intégration CPython restent à réaliser ; voir la [grille permanente](a-tester.md).

## 🗄️ SQLite statique 3.55.0

La [recette SQLite](../toolchain/build-sqlite.sh) fournit l'amalgamation **3.55.0** du 7 décembre 2026, [archive officielle](https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip) verrouillée par SHA3-256 publié et SHA-256 calculé. Le code distribué par le projet est [dédié au domaine public](https://sqlite.org/copyright.html) ; le paquet conserve la notice des sources. Le Shell SQLite n'est pas compilé.

Le [projet CMake générique](../toolchain/sqlite/CMakeLists.txt) impose VFS Unix et threads POSIX sérialisés (SQLITE_THREADSAFE=1), garde JSON natif et WAL ainsi que FTS3/4/5, RTree/Geopoly, métadonnées des colonnes, fonctions mathématiques, DBSTAT, Session/préupdate, notification et STMTVTAB. Le chargement dynamique non qualifié est explicitement omis (SQLITE_OMIT_LOAD_EXTENSION, absence des symboles load_extension vérifiée). Les applications peuvent enregistrer des extensions intégrées autorisées explicitement ; aucun chargement arbitraire de code.

### 📁 Contrat VFS Orbis (#354)

Le [patch VFS](../toolchain/sqlite-3.55.0-orbis-vfs.patch) est appliqué à l'amalgamation verrouillée. Le profil hôte qualifie la même adaptation ; aucune résolution de liens symboliques n'est revendiquée quand lstat/readlink ne sont pas disponibles (contrat ENOSYS). La normalisation lexicale des chemins est conservée, le dernier composant est ouvert avec O_NOFOLLOW. Utiliser uniquement des chemins physiques autorisés, sans dépendance à des liens symboliques ; l'option explicite SQLITE_OPEN_NOFOLLOW, qui promet également la vérification des composants parents, est refusée par SQLITE_CANTOPEN_SYMLINK sur le VFS Unix intégré. Pas de repli qui prétend avoir résolu un lien.

Le déplacement est contrôlé avec device/inode. Si stat masque l'inode (zéro), ouvrir en lecture seule et non bloquant, vérifier fstat et l'identité réelle, sans comparer les longueurs. Conserver les descripteurs du bon inode jusqu'à la fin des verrous POSIX ; ne jamais les réutiliser pour une autre ouverture. Un fstat nul/erroné échoue : aucune identité inventée. Si l'inode du descripteur est inconnu, le garder en quarantaine sous mutex jusqu'à fermeture du dernier inode suivi, refuser de nouvelles ouvertures/probes ambiguës (les appels déjà en vol peuvent encore être mis en quarantaine). L'application doit journaliser l'erreur et fermer/reprendre proprement ; ne pas ignorer un résultat HAS_MOVED.

SQLite conserve les options génériques TEMP_STORE=3 (temporaires en mémoire), DEFAULT_MMAP_SIZE=0x10000000 (limite initiale de mapping 256 Mio, pas une réservation de mémoire physique), FTS4 et Geopoly. L'amalgamation 3.55.0 utilise MAP_SHARED ; ne pas imposer MAP_POPULATE ni précharger les pages. Le profil effectif et l'usage des ressources restent à mesurer sur console.

### 📦 Préfixe et consommation

Préparer Bash, patch, unzip, OpenSSL pour l'empreinte SHA3, CMake, Ninja, LLVM 22, pkg-config et l'archive verrouillée. Construire un paquet par profil host/debug/release, dans une sortie neuve.

```bash
./toolchain/build-sqlite.sh "$MODE" "$SDK" "$SQLITE_ARCHIVE" "$OUTPUT"
./toolchain/test-sqlite.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags sqlite3
pkg-config --static --libs sqlite3
```

Le préfixe fournit libsqlite3.a, sqlite3.h/sqlite3ext.h, notice, profil, source, patch versionné, marqueur sqlite-vfs-contract (orbis-vfs-identity-v1), inventaire SHA-256 et métadonnées relocalisables. La fermeture statique exige Threads et math, les définitions de Session/préupdate et omission du chargement dynamique sont propagées au consommateur. Utiliser une racine exacte et éviter SQLite hôte ou les recettes dupliquées :

```cmake
find_package(SQLite3 3.55.0 EXACT CONFIG REQUIRED
             PATHS "${SQLITE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE SQLite::SQLite3)
```

Ne pas mélanger profils ni modifier un SDK actif. Toute migration d'une application avec bases existantes doit vérifier les schémas/SQL et la compatibilité sur copies synthétiques ou sauvegardées, conserver un retour arrière et respecter les données utilisateur.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte et Orbis Debug/Release construits avec SDK b72030c (LLVM 22.1.2). Trois exécutions hôte (C/C++/CMake) sur bases synthétiques vérifient WAL, second écrivain (SQLITE_BUSY), lecture concurrente, rollback/commit, refus contrainte/SQL/chemin invalide, FTS3/4/5, JSON, RTree/Geopoly, math, DBSTAT, Session, temporaires en mémoire, mmap_size, intégrité/réouverture. [Sonde VFS](../toolchain/test-sqlite-vfs.c) avec injections ENOSYS, stat/fstat inode zéro et EIO, déplacement/replacement, test de verrous POSIX sur deux inodes par processus séparés, refus et reprise après quarantaine, récupération du journal après sortie brutale du processus. Base synthétique SQLite 3.46.1 contrôlée en lecture seule (contenu, version, SHA inchangés).

Migration générique 3.39.4 : archive officielle repérée par SHA-512, compilée uniquement pour produire et relire une base temporaire ; création par 3.39.4, lecture/écriture WAL avec 3.55.0 puis intégrité et contenu relus par 3.39.4, user_version intact. Aucune base utilisateur. Reproductible avec :

```bash
./toolchain/test-sqlite-migration.sh "$HOST_PREFIX" "$SQLITE_3390400_ARCHIVE"
```

Six OELF C/C++/CMake D/R puis six depuis préfixes relocalisés conformes ; trace du lien et pkg-config vérifient le fournisseur réel. Ces preuves hôtes n'établissent ni le comportement des syscalls Orbis, ni les permissions/montages réels, ni la persistance matérielle. L'ancien paquet reste intact ; ne pas migrer une application sans qualification de ses propres schémas et fonctionnalités. Voir la [grille permanente](a-tester.md).

## 📄 Expat statique 2.11.0

La [recette Expat](../toolchain/build-expat.sh) fournit le parseur XML **2.11.0**, [publication officielle du 23 novembre 2026](https://github.com/libexpat/libexpat/releases/tag/R_2_11_0). Archive et notice MIT verrouillées SHA-256, signature vérifiée (clé primaire 3176EF7DB2367F1FCA4F306B1F9B0E909AF37285 obtenue sur profil mainteneur, confiance locale non certifiée). La bibliothèque statique conserve XML UTF-8 (char), espaces de noms, entités générales et DTD. Les exécutables, exemples, tests et docs amont ne sont pas inclus dans le paquet.

### 🔒 Entropie et ressources

Expat amont se replie sur temps/PID si les sources de vraie entropie échouent. Le [patch strict](../toolchain/expat-2.11.0-entropy.patch) exige getentropy (API du Kit), exclut l'implémentation faible et ne journalise pas le sel de hachage. Les deux entrées `XML_Parse` et `XML_ParseBuffer` échouent par `XML_STATUS_ERROR` et `XML_ERROR_UNEXPECTED_STATE` avec errno explicite en l'absence d'entropie ; une vraie erreur d'allocation garde `XML_ERROR_NO_MEMORY`. Aucun changement d'ABI publique. L'appelant peut fournir un sel de 16 octets issu d'une source de vraie entropie via `XML_SetHashSalt16Bytes`, jamais une constante ; le package ne remplace pas cette politique applicative.

Les protections d'amplification d'entités et d'allocation sont disponibles : les [définitions d'interface](../toolchain/expat-2.11.0-interface.patch) propagent XML_DTD/GE/NS vers CMake et pkg-config (les en-têtes amont conditionnent les déclarations de ces API). L'application doit fixer les limites selon son usage, conserver la protection de reparsing, refuser les entités externes si non autorisées (callback explicite qui retourne une erreur), et ne jamais résoudre implicitement des fichiers ou services externes. Le support DTD n'est pas une garantie de sécurité par défaut de tout usage XML.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM 22, pkg-config, patch et archive verrouillée ; construire host/debug/release dans une sortie neuve.

```bash
./toolchain/build-expat.sh "$MODE" "$SDK" "$EXPAT_ARCHIVE" "$OUTPUT"
./toolchain/test-expat.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags expat
pkg-config --static --libs expat
```

Le préfixe fournit libexpat.a, expat.h/expat_external.h, notice MIT, profil, source, patches, inventaire SHA-256 et métadonnées relocalisables. Sélection explicite de la racine :

```cmake
find_package(expat 2.11.0 EXACT CONFIG REQUIRED
             PATHS "${EXPAT_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE expat::expat)
```

Ne pas mélanger profils, fournisseurs hôte et cible ni modifier le SDK actif.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte et Orbis Debug/Release construits avec SDK b72030c (LLVM 22.1.2). Trois témoins hôte C/C++/CMake valident XML incrémental, UTF-8 multioctet et namespace, arrêt/reprise, DTD interne, XML malformé/Unicode invalide, refus entité externe sans I/O, amplification, limite d'allocation/configuration et erreur d'allocation injectée. L'injection d'échec getentropy teste uniquement les refus Parse/ParseBuffer ; le parcours positif utilise l'entropie système réelle (y compris sel explicitement fourni) et aucun sel n'est logué même avec diagnostic d'entropie demandé. Six OELF C/C++/CMake D/R puis six depuis préfixes relocalisés conformes ; trace du lien atteste libexpat du paquet, symboles publics de l'archive et getentropy réel du SDK. L'entropie et le comportement mémoire sur PS4 ne sont pas exécutés, voir la [grille permanente](a-tester.md).

## 🗜️ bzip2 statique 1.0.8

La [recette bzip2](../toolchain/build-bzip2.sh) fournit la dernière stable officielle **1.0.8**, [archive Sourceware](https://sourceware.org/bzip2/downloads.html) du 13 juillet 2019. Archive et notice de licence épinglées SHA-256, signature vérifiée (clé primaire EC3CFE88F6CA0788774F5C1D1AA44BE649DE760A). Le [projet CMake générique](../toolchain/bzip2/CMakeLists.txt) construit uniquement les sept sources de la bibliothèque, selon l'option amont de gros fichiers _FILE_OFFSET_BITS=64. Les APIs buffers, streaming et stdio sont conservées ; aucun exécutable ni dépendance tierce n'est inclus.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM 22, pkg-config et l'archive verrouillée. Construire un paquet par profil host/debug/release, dans une sortie neuve.

```bash
./toolchain/build-bzip2.sh "$MODE" "$SDK" "$BZIP2_ARCHIVE" "$OUTPUT"
./toolchain/test-bzip2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags bzip2
pkg-config --static --libs bzip2
```

Le préfixe fournit libbz2.a, bzlib.h, notice, profil, source, inventaire SHA-256 et métadonnées relocalisables. Sélection explicite de la racine :

```cmake
find_package(BZip2 1.0.8 EXACT CONFIG REQUIRED
             PATHS "${BZIP2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE BZip2::BZip2)
```

Conserver un paquet par profil, sans duplication de recette par consommateur ni substitution hôte. Pour les flux concaténés, l'appelant doit respecter la fin de chaque flux BZ_STREAM_END, préserver l'entrée restante et réinitialiser le décodeur ; aucune erreur CRC ou troncature ne doit être masquée.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte et Orbis Debug/Release construits avec SDK b72030c (LLVM 22.1.2). Trois exécutions hôte C/C++/CMake valident version, compression/décompression et égalité octets, streaming, deux flux concaténés, erreurs CRC/troncature/capacité/allocation et stdio sur fichier temporaire synthétique. Six OELF C/C++/CMake D/R puis six depuis préfixes relocalisés conformes ; trace du lien et pkg-config attestent le fournisseur réel. Exécution Orbis et comportement VFS/tempfile restent à qualifier sur console, voir la [grille permanente](a-tester.md).


## 🔒 Contrat descripteurs POSIX opt-in (#357)

Un descripteur valide ne prouve ni son état d'héritage ni son mode bloquant. Dans la libc OpenOrbis 0.5.4 de l'export b72030c, l'audit des objets libc.a montre que open.lo peut ignorer le retour F_SETFD après O_CLOEXEC, et socket.lo peut réessayer la création sans flags et ignorer F_SETFD/F_SETFL. fcntl.lo lit toujours le troisième argument avant l'appel _fcntl ; le transmettre explicitement pour GETFD/GETFL. Les en-têtes effectifs n'exposent pas SOCK_CLOEXEC, contrairement au header de base ; ne pas reproduire de bits Linux/musl. Les identifiants sceNet et les descripteurs POSIX ne sont pas assimilés. La déclaration/liaison de sceKernelFcntl ou sceNetGetsockopt/setsockopt ne garantit pas la sémantique matérielle.

Le [header générique](../runtime/ps4-kit/fd.h) est exporté dans include/ps4-kit/fd.h lors du prochain export SDK ; aucune modification des wrappers libc existants et aucune mutation du SDK actif. L'application opt-in possède le descripteur et garantit l'absence de mutation concurrente. Retour POSIX 0/-1 avec errno :

```c
#include <ps4-kit/fd.h>
/* Vérifier un état demandé sur un fd POSIX effectivement possédé. */
if (ps4_kit_fd_set_inheritable(fd, 0) < 0) { /* traiter errno */ }
if (ps4_kit_fd_set_nonblocking(fd, 1) < 0) { /* traiter errno */ }
/* À la création : le helper ferme le fd neuf exactement une fois si échec. */
int close_error = 0;
int fd_checked = ps4_kit_fd_prepare_new(fd_neuf, -1, &close_error);
```

Le contrôle lit réellement l'état (GETFD/GETFL), préserve les autres bits, modifie uniquement le bit concerné, puis relit l'état après le setter. Un succès sans état appliqué échoue EIO ; EINVAL/EACCES/EBADF et erreurs d'I/O restent visibles. Pour un fd neuf, -1 en paramètre nonblocking signifie mode non demandé ; 0/1 demandent explicitement bloquant/non bloquant. L'échec ferme exactement une fois, préserve errno principal et expose close_error (pas de retry risquant de fermer un autre fd). Ne pas appliquer au descripteur d'un tiers, ni à un identifiant sceNet.

Le [témoin](../toolchain/test-fd-contract.c) et [script](../toolchain/test-fd-contract.sh) sont intégrés au check natif. Hôte C/C++ avec sanitizers : échecs injectés, setter ignoré, conservation de l'erreur principale et erreur de fermeture séparée, lecture/seek d'un fichier synthétique, TCP loopback et bascule bloquant/non bloquant observée. Quatre OELF C/C++ D/R conformes sur b72030c. Le témoin cible rapporte séparément fcntl POSIX et sceKernelFcntl sur le fd de fichier, sans traiter l'un comme substitut de l'autre. Pour préparer les artefacts de test sans exécution cible :

```bash
./toolchain/test-fd-contract.sh "$SDK" "$CREATE_FSELF" "$OUTPUT"
```

> [!WARNING]
> Ces tests ne garantissent pas la sémantique matérielle Orbis. Un retour EINVAL demeure un échec, aucune conversion d'erreur, traduction socket brute ou présomption de non-héritage. Le port CPython utilise ce contrôle en opt-in ; la migration d'une application ayant besoin d'une sémantique Orbis spécifique reste bloquée par [#357](https://github.com/Nabouna32/PS4-Kit/issues/357) jusqu'à qualification effective. Voir [grille permanente](a-tester.md).

## 🐍 CPython statique 3.14.11 (#338)

Le Kit fournit le runtime générique [CPython 3.14.11](https://www.python.org/downloads/release/python-31411/) (maintenance du 8 décembre 2026). Archive officielle SHA-256 et identité Sigstore vérifiées ; notice CPython, documentation des logiciels incorporés, notices HACL* et mpdecimal conservées. Pas de sources tierces ni binaire commis dans Git. La branche 3.14 est conservée pour la compatibilité des applications existantes ; une migration 3.15 demande une qualification ABI séparée.

Le [configure](../toolchain/configure-cpython.sh) vérifie le SDK LLVM 22, les manifestes, profils et métadonnées des fournisseurs exacts : SQLite 3.55.0 VFS Orbis, OpenSSL 3.5.10, Expat 2.11.0, bzip2 1.0.8, XZ/liblzma 5.8.5, Zstandard 1.6.0, zlib 1.4 du SDK1bec123 et fournisseur hôte Kit 1.4 explicites, identité zlib comparée au fournisseur OpenSSL. Les anciens paquets b72030c/zlib 1.3 restent immuables. Libffi 3.8.3 appel-only est vérifiée mais non liée : _ctypes requiert des callbacks exécutables indisponibles. Le [patch Orbis](../toolchain/cpython-3.14.11-orbis.patch) identifie le triplet et adapte deux inclusions, conserve le GIL standard et l'ABI wchar_t 16 bits ; implémentation pthread des verrous sans présumer les sémaphores POSIX. Le [patch FD](../toolchain/cpython-3.14.11-fd-check.patch) active le contrôle POSIX opt-in précédent en hôte et cible : pas de cache de succès atomique entre descripteurs, relecture effective et propagation des erreurs de _Py_set_inheritable. Le header canonique Kit est consommé depuis la source versionnée lors du build, copié avec son empreinte et patch dans le manifeste ; le SDK exporté actif ne change pas. Aucun contournement de validation des fd, aucun chemin propre à une application.

### 📦 Préfixe et consommation

Préparer Bash, LLVM 22, Make, CMake/Ninja, pkg-config, patch, create-fself, archive verrouillée et un Python hôte **3.14.11** exact. Pour l'amorçage hôte, construire les sources amont dans une sortie distincte avec configure --disable-shared --without-ensurepip --disable-test-modules et make. Les paquets de qualification hôte utilisent leurs propres bibliothèques Kit et la zlib statique hôte Kit 1.4 (pas l'archive Orbis).

```bash
./toolchain/configure-cpython.sh "$MODE" "$SDK" "$PYTHON_ARCHIVE" "$BUILD_PYTHON" "$OUTPUT" \
  "$OPENSSL_PREFIX" "$EXPAT_PREFIX" "$SQLITE_PREFIX" "$BZIP2_PREFIX" "$XZ_PREFIX" "$ZSTD_PREFIX" "$LIBFFI_PREFIX" "$ZLIB_PREFIX"
./toolchain/build-cpython.sh "$MODE" "$OUTPUT" "$BUILD_PYTHON"
./toolchain/test-cpython.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" \
  "$OPENSSL_PREFIX" "$EXPAT_PREFIX" "$SQLITE_PREFIX" "$BZIP2_PREFIX" "$XZ_PREFIX" "$ZSTD_PREFIX" "$ZLIB_PREFIX"
```

Le profil host utilise ZLIB_PREFIX hôte Kit 1.4 explicitement, pas une recherche de bibliothèque système. En debug/release ZLIB_PREFIX est exactement la racine SDK ; l’archive et les en-têtes zlib sont attestés, comparés à la fermeture OpenSSL et vérifiés au moment de la consommation. Le paquet fournit libpython3.14.a (uniquement CPython et composants internes mpdecimal/HACL*), en-têtes et pyconfig.h, inventaire de modules optionnels, dépendances exactes et manifestes, notices, ZIP standard déterministe stocké sans compression. Les modules pure Python et ressources sont conservés hors tests et ensurepip ; les métadonnées sysconfig sont dérivées des variables d'ABI/configuration effectivement générées, sans chemins de compilation ni promesse de construction d'extensions dynamiques. Le profil Release enlève les sections de débogage de l'archive (pas les symboles ABI), Debug conserve ses symboles/données de débogage. Sur le candidat qualifié, libpython Release passe de 72 Mio à 14 Mio (liste des symboles externes définis identique), préfixe 86 à 28 Mio ; les six OELF D/R du nouveau préfixe sont conformes. Le ZIP identique est reproductible ; les archives de compilation et informations de débogage ne sont pas déclarées bit-à-bit identiques entre répertoires/machines.

Pour pkg-config, fixer PKG_CONFIG_PATH vide et PKG_CONFIG_LIBDIR à la liste **explicite** des répertoires lib/pkgconfig de CPython, des six fournisseurs liés et du SDK ; contrôler les manifestes par profil. Utiliser pkg-config --static --cflags --libs ps4kit-python. Pour CMake, définir PS4KitPython_SDK et PS4KitPython_OPENSSL, PS4KitPython_EXPAT, PS4KitPython_SQLITE, PS4KitPython_BZIP2, PS4KitPython_XZ, PS4KitPython_ZSTD aux racines exactes ; pour le profil hôte définir PS4KitPython_HOST_ZLIB_ROOT. Le paquet contrôle les manifestes, profils et empreintes des archives effectivement liées.

```cmake
find_package(PS4KitPython 3.14.11 EXACT CONFIG REQUIRED
             PATHS "${CPYTHON_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE PS4KitPython::Python)
```

L'application définit elle-même le chemin de python314.zip avec PyConfig.module_search_paths_set et PyWideStringList_Append, conserve la politique de permissions et traite les erreurs PyStatus/Py_FinalizeEx. Voir le [témoin C/C++](../toolchain/test-cpython.c). Ne pas intégrer un deuxième runtime, ne pas ajouter de recettes universelles dupliquées et ne pas supposer que le préfixe hôte correspond au chemin d'exécution cible.

### 🔧 Chemins PyConfig explicites (#552)

Le [patch de calcul des chemins](../toolchain/cpython-3.14.11-explicit-path.patch) ne recherche pas de pyvenv.cfg facultatif lorsqu’une configuration isolée, sans environnement, indique explicitement home, module_search_paths_set et les six sorties non vides executable/base_executable, prefix/exec_prefix et base_prefix/base_exec_prefix. Les configurations normales et partielles conservent la découverte amont. Cette correction ne traduit aucune erreur et ne modifie ni permissions ni accès ZIP/FileIO. Un ZIP standard manquant doit toujours échouer.

Le configure exécute les [mocks du calcul](../toolchain/test-cpython-path-config.py), verrouille l’empreinte du patch, et le build atteste aussi l’en-tête gelé getpath.h utilisé par le runtime. Pour ce nouveau paquet, ajouter l’argument final explicite `explicit-paths` à test-cpython.sh (les anciens paquets restent identifiables et immuables). Le [témoin C](../toolchain/test-cpython-path-runtime.c) compare les six sorties et le ZIP demandé, avec une sentinelle venv synthétique ; en hôte il couvre les chemins complets, la découverte partielle conservée et l’échec du ZIP absent. En cible il est lié sans exécution matérielle.

Qualification #552 sur WSL le 28 décembre 2026 : paquet distinct recette f49fe968f05d322519924dc2a3d809554e3bd4ba, SDK cible c9cef58 (manifeste 3c7613403c28191cb3048b694ef16b672512e534385aa51474cf69486c1eeac9). Les trois builds et les trois tests après relocation passent ; hôte C/C++/CMake et témoin des chemins explicites/partiels PASS, ZIP manquant refusé avec diagnostic encodings. Quatre OELF par profil cible et par emplacement (16), sans exécution console. Comparés au précédent paquet #473, les 3606 symboles externes hôte et 3601 par profil cible sont identiques (ensemble nom/type), ZIP bit-à-bit identique. Manifestes SHA-256 : hôte ea894a23215d0ab8cc79e6cd25da8237bd0414944f200cc69aaa6b2e3c48cae4 (296 fichiers), Debug de528381c7c8edcc71ef6744d69089104b97ac826ee294308dcd60d4572326ad (297), Release 8cec5a5048c7b847bb409e8f36fb30cf35fd8f5298d36f4f098cdd4e0079e1be (297). Contrôle natif complet RC0. Le patch et l’en-tête gelé sont attestés dans les trois manifestes, sans prétendre une archive binaire reproductible. Les chemins explicites ne résolvent pas le contrôle FD #357, ni la qualification de uname #554. Aucun paquet actif consommateur modifié.

### 🔧 Disponibilité de uname sur Orbis (#554)

Le SDK c9cef58 déclare et définit uname, mais son membre libc.a uname.lo (SHA-256 eb8c72883e7bd639fa364fdb7568074aa5a6af5ae4132421e08145c0deff118d) appelle uniquement ___errno_location, écrit 78 (ENOSYS confirmé avec le header et le compilateur cible) et retourne -1, sans remplir utsname. Ce constat est spécifique à la libc verrouillée (SHA-256 dd3f25830490bc0aab6a87a1bce890a502e2ec874ac8c3169e37210c4e49aef7), pas une affirmation d'absence de symbole ou une exécution réelle.

Le configure cible indique explicitement ac_cv_func_uname=no : pas d’API os.uname annoncée mais inutilisable, aucune modification hôte. Le build vérifie HAVE_UNAME absent, marque uname-contract unavailable-orbis dans le manifeste et refuse toute référence non résolue uname dans libpython. platform.uname conserve le comportement amont documenté pour une fonction absente (sys.platform, nom de nœud si disponible et chaînes vides pour les informations inconnues), sans valeur système inventée ; l’OSError d’une fonction hôte présente reste propagé. Le processeur est résolu tardivement par l'amont et la tentative d'import subprocess peut être indisponible sur ce profil.

Qualification sur WSL 28 décembre 2026 : recette 763c6e0643234a832396a187c928c620f6dfb38f, nouveau paquet Debug/Release c9cef58 (297 fichiers chacun) ; manifestes SHA-256 Debug 84e692d501f5be886b19063f2a1fd8e7aa6d2cf9a9978ec4ec68a8f04720ba4c et Release a31d03e75a90d826ead844a3b5fa972857bfee58ec5a019cd0f5225ea240d5a9. Hôte inchangé : réutiliser exactement f49fe968 vérifié ci-dessus, sans dupliquer l’archive ; nouveaux tests hôte en six cycles passent (os.uname normal, OSError injecté propagé, fonction absente simulée sans changement du runtime). Les deux nouveaux ZIP standard sont identiques D/R, SHA-256 150d6c078d3d517b8219879c608b1e6c9d5b7a8d5cd507959f48f990e38cb5d8 ; par rapport à #552 seules deux entrées sysconfig changent et uniquement HAVE_UNAME 1→0, aucune suppression de modules/ressources, ensemble des symboles externes identique. D/R et relocation : témoins C/C++/CMake/chemins (16 OELF) qualifiés sans exécution cible ; contrôle natif complet RC0. Le paquet #552 reste historique et intact, sans deuxième runtime applicatif ; #357 reste bloquant pour promotion.

### 🧪 Qualification et capacités

Requalification #473 sur WSL 28 décembre 2026 : zlib compile/runtime 1.4 et OpenSSL 3.5.10 exacts, _zstd/compression.zstd 1.6.0 toujours obligatoires. ZIP original en mémoire écrit/relu avec les cinq méthodes STORED/DEFLATED/BZIP2/LZMA/ZSTANDARD, contenu et CRC exacts, en plus des ressources ZIP standard. Hôte C/C++/CMake, six cycles par préfixe, imports, compression, XML, SQLite mémoire, SSLContext/empreinte SHA, threading et sysconfig ; garde FD inchangée, lecture ZIP fd non héritable, fd fermé refuse EBADF, socket non héritable et TCP/TLS loopback certificat synthétique (nom accepté/refusé), aucune requête externe. Refus _ctypes/extension dynamique/_uuid/_remote_debugging. D/R six OELF puis six depuis préfixes relocalisés et tables dynamiques, neuf archives exactes ; ancien paquet préservé. Profil Release sans DWARF toujours conforme. SDK1bec123, recette ce4e4a5 ; 294 fichiers hôte et 295 D/R, ZIP 677 entrées, SHA256 97ad198b0df5d7aabee89b5f514abbe8f4af44f14613d0ed9b8e796743183d90 commun D/R (hôte 086483c4866e376b77665f706c5cadd5db2ddbb1176ff1bb01b0375486d6b844), nouvel inventaire sans débogage de processus. Contrôle complet RC0.

> [!WARNING]
> Le build configure les modules statiques compatibles à la liaison ; ce n'est pas une validation des comportements matériels. _ctypes, _multiprocessing, _posixshmem/_posixsubprocess, curses, dbm/gdbm, readline et Tk sont désactivés (closures, services, dépendances ou UI non qualifiés) ; _uuid reste explicitement désactivé partout (aucun libuuid système implicite). _remote_debugging et process_vm_readv sont aussi désactivés dans ce profil : la sonde de liaison Orbis seule annonçait PROCESS_VM_READV_SUPPORTED=1, contrat de lecture de mémoire d’un autre processus non qualifié ; ce choix ne prétend pas que le symbole soit absent. Test modules et chargement d'extensions dynamiques omis. Les capacités des modules socket, FD, chemins, mmap, processus/permissions et les ressources standard (certificats/TZ externes) restent à vérifier selon le système réel ; ne jamais masquer un échec système ni supposer qu'un add-on binaire fonctionne. **La promotion vers un consommateur dont le port requiert des sémantiques Orbis particulières est bloquée par [#357](https://github.com/Nabouna32/PS4-Kit/issues/357)**. Les primitives socket (non-blocage, flags de création) et descripteurs/FileIO (héritage, EINVAL, lecture ZIP) exigent un contrat générique justifié et une requalification. Ne pas adopter de constante de socket non qualifiée, ignorer globalement _Py_set_inheritable ni exempter des fichiers sans contrôle ; une politique applicative explicite conserve les erreurs et droits. Chaque consommateur valide ensuite ses extensions et son cycle de vie avant migration. Les essais matériels restent tous ⚪ dans la [grille permanente](a-tester.md).


## 🗜️ Brotli statique 1.2.1 (#362)

Le [fournisseur Brotli](../toolchain/build-brotli.sh) fournit l'encodeur, le décodeur et le dictionnaire commun pour les protocoles et fichiers compressés, sans CLI. [Version officielle 1.2.1](https://github.com/google/brotli/releases/tag/v1.2.1) (21 octobre 2026), commit db24a98aed38a16de78cc05ca15cdd8dc2a0d92d et archive codeload verrouillés par SHA-256, commit non signé (aucun asset source signé). Licence MIT vérifiée et conservée. Ne pas dupliquer ces trois archives dans chaque recette consommatrice.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM 22, pkg-config et l'archive verrouillée. Construire chaque profil dans un répertoire neuf hors export SDK actif, contrôles et métadonnées relocalisables.

```bash
./toolchain/build-brotli.sh "$MODE" "$SDK" "$BROTLI_ARCHIVE" "$OUTPUT"
./toolchain/test-brotli.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs libbrotlienc libbrotlidec
```

```cmake
find_package(brotli 1.2.1 EXACT CONFIG REQUIRED
             PATHS "${BROTLI_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE brotli::brotlienc brotli::brotlidec)
```

Le préfixe fournit libbrotlicommon.a/libbrotlidec.a/libbrotlienc.a, en-têtes, notices, fichiers pkg-config relatifs et configuration CMake profilée. Un consommateur qui décompresse seulement peut lier brotli::brotlidec et sa dépendance commune, sans imposer l'encodeur. La fermeture statique inclut math. Le paquet refuse les profils CMake incompatibles, les sondes contrôlent les archives effectivement liées et l'inventaire SHA-256. Respecter les notices MIT avant redistribution.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte/Orbis Debug/Release construits avec SDK b72030c (LLVM 22.1.2). Trois exécutions hôte C/C++/CMake du [témoin](../toolchain/test-brotli.c) vérifient les versions exactes, compression/décompression d'octets synthétiques 8 Kio, flux vide et streaming en blocs de tailles différentes, identités des contenus. Six OELF C/C++/CMake Debug/Release, puis six depuis préfixes relocalisés, conformes ; trace exacte des trois archives. Pas de test PS4 réel, pas de test de flux malformé dans cette qualification. Voir [grille permanente](a-tester.md). Intégration libcurl à qualifier dans #361.

## 🛠️ create-fself 1.3 : candidat correction table de sections ELF (#437)

Source officielle OpenOrbis create-fself f2da6229684ce320f673c06fceac9c218f621788 (v1.3, source codeload SHA calculé ccd3f136d20464a164767d6d87c83264443aa7836378800e5a0003517341218b, GPLv3, notice et patch conservés ; fournir source correspondante si redistribution, aucun binaire publié). Go1.26.8 linux/amd64, binaire compilateur SHA 6deac894e8940b8bb30a66082af46dca562fcfcdb68bf7ca3b9f768c312e9ece, modules locaux seulement (GOPROXY=off), cache isolé.

Défaut amont : l'offset de section est calculé par multiplication uint16 avant conversion uint64, déborde dès index 1024 avec sections ELF64 de 64 octets. SHT_DYNAMIC non réécrite tandis que PT_DYNAMIC est correct ; l'erreur était également ignorée par l'appelant. Patch étroit : élargissement avant multiplication, erreur section absente propagée. Aucune modification du contenu dynamique, des segments ni des aspects de signature/protection.

```bash
./toolchain/build-create-fself-candidate.sh "$GO" "$CREATE_FSELF_SOURCE_ARCHIVE" "$OUTPUT"
./toolchain/test-create-fself-candidate.sh "$SDK" "$ELF_SYNTHESE_DEBUG_LARGE" "$OLD_CREATE_FSELF" "$OUTPUT/prefix"
python3 -B toolchain/check-oelf-dynamic.py "$OELF"
```

Tests unitaires sur ELF64 synthétique : l'amont échoue index1024 et accepte section absente ; candidat passe indices10,1023,1024,1434,1524 et refus section absente, octets hors section et entrée intacts. Comparaison réelle sur ELF synthétique TagLib Debug (SHA entrée 5956fa32f514c7fb05b9c04c0f8d2ec88cc87b9667b26c673564b82627425a28) : ancien index1524/1570 averti, candidat SHT_DYNAMIC=PT_DYNAMIC offset 0x1750f20 taille0x260, readelf sans avertissement. 24 449 408 octets OELF identiques hors trois champs Addr/Off/Size de SHT_DYNAMIC (24 octets). Ancien OELF SHA 6e68cf4ffa25e248436b036a6616751a1c4243560839978fdee2ef017f1471, nouveau 4bd8f9d8853abedd42e8c601fe6286595752ec2c5bc62500f17789d5311a037c. TagLib D/R5+5 et Exiv2 D/R3+3 OELF avec candidat RC0, zéro avertissement SHT_DYNAMIC. Deux builds indépendants bit-identiques, binaire candidat SHA 8af470e3934d2457ebafc290775c4d5638c248ace639aa5e893c4ba9057f2744, manifeste 77b8076d8ffb59827fd1399fddfd5224be5eb177f3db61521c9401aa5508af57.

> [!NOTE]
> Outil candidat indépendant, aucun remplacement de l'outil hôte actif ou SDK consommé. Qualifier les consommateurs sur ce binaire avant une promotion de leur verrou. Aucun lancement PS4 ni modification des protections ; seul le contrat métadonnées/liaison est attesté.

## 📷 Exiv2 statique 0.28.9

Fournisseur générique métadonnées images C++17 mémoire, source codeload commit officiel b0859fc61fea5dedfc898aece6b15893ddf4314e, tag annoté vérifié par API GitHub, archive SHA calculé 4f6842609d10f9f9de8b6e6b34198df09116ee77ef0614ac1d7f4f946a2eee51. Notices COPYING et LICENSE conservées (GPL-2.0-or-later ; obligations de redistribution statique à respecter, aucun binaire publié). Profil initial PNG/BMFF/Brotli, données objectifs et iconv libc activés, XMP/video/web/filesystem/NLS/inih/outils désactivés explicitement. Profil riche XMP/vidéo distinct qualifié ci-dessous #440. Aucun système FreeBSD procstat ni lecture /proc sur Orbis, diagnostic visible « unavailable on Orbis » ; conversion iconv libc vérifiée par liaison réelle, pas de stub.

```bash
./toolchain/build-exiv2.sh "$MODE" "$SDK" "$EXIV2_ARCHIVE" "$BROTLI_PREFIX" "$ZLIB_PREFIX" "$OUTPUT"
./toolchain/package-exiv2.sh "$MODE" "$OUTPUT" "$BROTLI_PREFIX" "$ZLIB_PREFIX"
./toolchain/test-exiv2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$BROTLI_PREFIX" "$ZLIB_PREFIX" "$CREATE_FSELF"
# En mode host, ajouter un dossier de mires créé par :
./toolchain/make-test-exiv2-fixtures.py "$FIXTURE_DIR" "$CJXL" "$DJXL" "$FFMPEG"
```

CMake : fixer EXIV2_ZLIB_ROOT et EXIV2_BROTLI_ROOT exacts, importer exiv2 0.28.9 EXACT CONFIG et cible Exiv2::exiv2lib. CMake prouve iconv libc par compilation ET liaison, refuse fournisseur externe ; PC `--static` libbrotlidec/common 1.2.1 et zlib1.4 exacte, aucun lien système implicite. Hôte C++17/C++20/CMake 3/3 deux fois : TIFF, PNG zTXt/eXIf et vrai JXL brob Exif 2×2 orientation 1, conversion Latin1→UTF8. Mires originales reproduites bit à bit : TIFF b8958627fa830985ea6ff6e68d6d7ef06e06ea37340c50764df6449658068d5f, PNG b5d1a82782b2bb5cf58b7c5266ec375e20740fbdfbcdd64013d53a71003ce5d4, JXL b4e541c3b41e3d0b9f581be6f04506d54dda0c78762d61afd61dd412a6ceb6ac ; cjxl/djxl 0.11.1 (Ubuntu libjxl-tools 0.11.1-6ubuntu4.4, paquet SHA officiel 2fabfdddd305902bd830898e53291e62a382e137f21ef5a25043a18a9778dc3f extrait hors système) et FFmpeg existant, pixels 2×2 décodés exacts SHA 81f9456ee0bb909b7fb7c887c21c21f9fc45430e881dd5d92450609410fc3936. Aucun média utilisateur ni image protégée.

D/R six OELF puis six depuis préfixes relocalisés, quatre archives exactes dans traces sans procstat ni iconv externe. 59 fichiers/profil H 162160896d3e18991330682d446481e36d3aa7f05e85208e8d5fc45b57b6d295, D 51558dc1967a84b6437de7420d3d34d04db5c7fc1748acfb54e23168f283f93f, R d9d3ae228b00abf6d2309718ea52a70182b858b595551b2a6af0fc2c8cbf3a2f. Avertissement outil historique SHT_DYNAMIC/PT_DYNAMIC en Debug #437, vérificateur de segments RC0 ; candidat corrigé revalidé D/R sans avertissement (voir ci-dessus), aucune exécution cible ni promotion automatique.

### 📹 Profil riche XMP et métadonnées vidéo

#440 ajoute un profil `rich` distinct, sans remplacer le profil de base. XMP intégré au fournisseur Exiv2, toolkit embarqué sous BSD-3-Clause (notice `doc/COPYING-XMPSDK` SHA e85172c383c48af915f85d30da66037f5e35b62000019a295989b8a1a561eaa5), Expat Kit 2.11.0 exact, libz 1.4 unique et Brotli statique exacts. L'option amont `BanAllEntityUsage=1` est présente dans les trois commandes de compilation de l'adaptateur ; le validateur et l'adaptateur refusent DOCTYPE, aucun chargeur d'entités externe ajouté. Web, système de fichiers implicite, NLS, inih et outils restent désactivés. Aucun accès utilisateur ou réseau.

```bash
./toolchain/build-exiv2.sh "$MODE" "$SDK" "$EXIV2_ARCHIVE" "$BROTLI_PREFIX" "$ZLIB_PREFIX" "$OUTPUT" rich "$EXPAT_PREFIX"
./toolchain/package-exiv2.sh "$MODE" "$OUTPUT" "$BROTLI_PREFIX" "$ZLIB_PREFIX" "$EXPAT_PREFIX"
./toolchain/test-exiv2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$BROTLI_PREFIX" "$ZLIB_PREFIX" "$CREATE_FSELF" rich "$EXPAT_PREFIX"
# Hôte : générer les mires image puis ajouter les mires vidéo dans le même dossier.
./toolchain/make-test-exiv2-video-fixtures.sh "$FIXTURE_DIR" "$FFMPEG"
./toolchain/test-exiv2.sh host "$SDK" "$OUTPUT/prefix" "$BROTLI_PREFIX" "$ZLIB_PREFIX" "$CREATE_FSELF" "$FIXTURE_DIR" rich "$EXPAT_PREFIX" "$OUTPUT/exiv2-b0859fc61fea5dedfc898aece6b15893ddf4314e"
```

CMake : `EXIV2_FEATURE_PROFILE=rich`, `EXIV2_EXPAT_ROOT` explicitement requis en plus des autres fournisseurs, cible Exiv2::exiv2lib. Refus du profil riche sans sélection : constaté. PC statique inclut expat=2.11.0 ; les cinq archives réelles sont vérifiées dans chaque trace. Le correctif LP64 supprime la discordance des arguments XMP avec les formats long long/unsigned long et préserve la conversion hex signée ; Expat utilise les API de position 64 bits. Le correctif Matroska aligne à droite les entiers EBML à largeur variable avant lecture 64 bits : auparavant le WebM original donnait largeur 64<<56 et hauteur 48<<56, après correction 64×48 et TimecodeScale=0.001, durée1000 ms.

Hôte C++17/C++20/CMake 3/3 deux fois : toutes les anciennes mires images, trois propriétés XMP avec texte Unicode sérialisées et relues, API toolkit compilée depuis les en-têtes du build pour valeurs décimales 64 bits 0/±4294967297/min/max et hex 0x100000001. Quatre mires 64×48 de trois images, sans audio, produites par FFmpeg 7.0.2 hôte SHA e7e7fb30477f717e6f55f9180a70386c62677ef8a4d4d1a5d948f4098aa3eb99 et reproduites bit à bit : MP4 durée1000 ms, WebM 1000 ms, AVI 999 ms et dimensions exactes ; ASF SendDuration=10000000 unités 100 ns (1 s), dimensions absentes et codec classé à tort dans audio dans cette première version, corrigés par #480 ci-dessous. Ce témoin n'établit pas toutes les métadonnées de tous les conteneurs ni la capacité de décoder une vidéo. Profil base historique revalidé 3/3 hôte sans mutation.

D/R C++17/C++20/CMake, trois OELF par profil puis depuis préfixes relocalisés et permanents, vérification sections dynamiques #442. 67 fichiers par profil ; recette 67fea8a, SDK1bec123, H ea04fa04ec1460c419a5059b4badcb45bf534089c6c805cdfb6fb833def20613, D 934914284f8535baf0abee86ad7799704e00b508d36242e7ee0538c63732e762, R 0fa3b2166238b77eaa6db715cc0c14f66d56b92580eba11b9cc231620e01c7e3. Aucun ancien paquet modifié, aucune exécution PS4 réelle ni substitution consommateur automatique.

### 📹 Extension ASF qualifiée

#480 maintient le même profil riche et la même source amont, avec correctif indépendant : les dimensions du type vidéo proviennent des deux DWORD little endian du bloc spécifique (sans lire les données du codec) ; code de type du Codec List 1 vidéo / 2 audio, sans multiplication erronée ; longueur des chaînes de nom et description en unités UTF16 convertie en octets, types inconnus ne deviennent pas audio. Les deux parcours restent bornés à leur objet, sans accès externe. Référence de comportement : [encodeur ASF FFmpeg](https://github.com/FFmpeg/FFmpeg/blob/n9.1/libavformat/asfenc.c) et [démultiplexeur ASF FFmpeg](https://github.com/FFmpeg/FFmpeg/blob/n9.1/libavformat/asfdec_f.c) sous LGPL, aucun texte ou code provenant d'une spécification sous EULA. Pas de traitement de données protégées ni décodage revendiqué.

Mire ASF originale sans audio : 64×48, SendDuration=10000000 (100 ns), CodecName `wmv2`, CodecInfo `WMV2`, aucune propriété audio codec. Seconde mire originale 64×48 avec flux audio silencieux WMAV2 (pas de contenu audio tiers), fichier SHA 65c86f6f7320578d95b23136cda8aeb4ab0772384dc6377106a16acf395a579f reproduit bit à bit, SendDuration=10430000 (durée de l'en-tête, pas une mesure de lecture), vidéo `wmv2` et audio `Windows Media Audio V8` distincts. Les deux sont générées avec le même script vidéo. Le témoin découvre la présence du correctif dans le manifeste : l'ancien paquet conserve ses quatre mires et résultats.

Hôte C++17/C++20/CMake 3/3 deux fois, XMP Unicode/LP64 et les cinq mires vidéo, trois mires images. D/R trois OELF par profil puis relocalisés et permanents, sections dynamiques vérifiées ; cinq archives exactes. Ancien profil riche revalidé 3/3 hôte sans mutation. Nouveau paquet recette 991ffa2, SDK1bec123, 68 fichiers/profil H 9aef032511fba57efd4ac6a3894ff78d5d0605a2ab9ad927aab3e4df37f2c065, D 7512ef42541403474c6407486bf15e2f01c37f3f43bdcf4d11316d2c22bc4c50, R 3874bfa49943561156cedb21751cdec7f163c0ffa7be7908d293c32498f31e3d. Aucune exécution PS4 réelle. L'image et les noms codecs sont des métadonnées ; aucune validation de décodage, de l'ensemble des descripteurs ASF, des pistes multiples arbitraires ou du codec audio binaire.

## 🧱 fmt statique 12.2.1

Fournisseur générique C++17/PIC et binding C de la [release officielle 12.2.1](https://github.com/fmtlib/fmt/releases/tag/12.2.1), commit 208219daff58f2a7438f6931cc2ddc358acf33ef et SHA publié de l'archive zip 870a49acec5bcdab236aeea834ebd7f0b8548a7d8cea33c996b6873a37f2d50c. Notice MIT conservée (SHA a65fcc5a1095fc33cc37e4fff69366e49d7e92f613558a2b95ed1b70e33758b4). Commit unsigned selon API ; bundle intoto SHA officiel et sujet digest exacts, vérification cryptographique non établie (outils disponibles incompatibles avec ancien format/issuer). Ne pas prétendre une attestation signée vérifiée. Bibliothèques statiques `libfmt.a` et `libfmt-c.a`, même basename Debug/Release, C++17, PIC, API OS explicite, module/docs/fuzz non construits.

```bash
./toolchain/build-fmt.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-fmt.sh "$MODE" "$OUTPUT"
./toolchain/test-fmt.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

CMake `find_package(fmt 12.2.1 EXACT CONFIG REQUIRED PATHS "${FMT_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` et `fmt::fmt`, `fmt::fmt-c` (projet C/C++, liaison C++), ou `fmt::fmt-header-only` à sélectionner comme alternative sans dupliquer l'implémentation statique. PC statique `fmt` et `fmt-c` (Requires privé fmt exact ; compiler le C en C et lier avec le pilote C++). Garde profil et fournisseur importé, refus du profil cible sur hôte constaté. Aucun chemin temporaire compilateur dans métadonnées.

Correctif local `fmt::file` : seulement si l'appelant demande explicitement O_CLOEXEC et/ou O_NONBLOCK, les flags sont relus avec la garde commune ps4-kit/fd.h. Échec visible, fermeture unique du fd neuf et erreur principale conservée ; aucune présomption de succès de fcntl. Les flags non demandés, les API dup/pipe et le reste de la libc ne sont pas modifiés. Ce contrôle n'établit pas l'atomicité ou la disponibilité des opérations sur console.

Hôte six sondes (C++17/C++20/C binding et CMake C/C++/header-only) deux fois : conversion nombres signés 64 bits, flottants, format compilé, UTF-8 Unicode, chrono, ranges, wchar natif, fichier temporaire choisi explicitement avec relecture vraie de CLOEXEC/NONBLOCK et octets exacts, pipe local synthétique sans processus. Binding C longueur/données exactes, aucun log utilisateur. D/R six OELF par profil puis relocalisés et permanents, table dynamique #442, archives exactes et aucun fmt statique lié au témoin header-only. Le SDK cible wchar16 compile et lie le témoin ; désassemblage de wcslen libc confirme lecture d'unités 16 bits, mais aucune exécution large sur console n'est qualifiée. Nouveau paquet recette b7fe9cb, SDK1bec123, 30 fichiers H baa9dea1015de9b155f30fa158c23242c64061e971c54f923bd11945a0e457ce, D c1e96a8e517758402d7da1683ce6710be823c26ad6dd59903bd8139be79c8cb1, R 8e0807bc4d71f96bceb80fbde448229156d8456c44df5e40ba8e4de758b85dd8. Aucune PS4 réelle ni substitution consommateur avant qualification spdlog externe exact.

## 🧱 spdlog statique 1.17.0 — fermeture fmt compilée

Fournisseur générique C++17/PIC du [tag officiel v1.17.0](https://github.com/gabime/spdlog/releases/tag/v1.17.0), commit 79524ddd08a4ec981b7fea76afd08ee05f83755d, source codeload épinglée SHA c6dee844e35a54cc80e3ab76aae2310763e0b49c7397549dfa4d4657d9737138, notice MIT SHA d678c20826e1392578508e1c78649a1e3c31bda05ef4388d967dbd654461b140. Tag/commit unsigned selon API, pas de revendication signature. Fmt compilé 12.2.1 du Kit obligatoire et manifeste exact : aucune copie embarquée, pas de substitution std::format ni fmt header-only. Le correctif CMake cite le suffixe Debug vide, sans changer le basename libspdlog.a. Le correctif de compatibilité fmt≥12.2 utilise directement `fstring.get()` plutôt que conversion implicite dépréciée ; aucune suppression globale d'avertissement.

```bash
./toolchain/build-spdlog.sh "$MODE" "$SDK" "$ARCHIVE" "$FMT_PREFIX" "$OUTPUT"
./toolchain/package-spdlog.sh "$MODE" "$OUTPUT" "$FMT_PREFIX"
./toolchain/test-spdlog.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$FMT_PREFIX" "$CREATE_FSELF"
```

CMake `SPDLOG_FMT_ROOT` absolu obligatoire, `find_package(spdlog 1.17.0 EXACT CONFIG REQUIRED PATHS "${SPDLOG_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` puis `spdlog::spdlog` ; alternative spdlog_header_only avec le même fmt compilé, sans lier libspdlog.a simultanément. PC statique `spdlog` requiert fmt=12.2.1 et threads, aucun include bundled. Vérification du manifeste fmt exact, refus sans racine explicite constaté ; profils H/D/R distincts. Options conservées : logger par défaut actif, fwrite_unlocked disponible, décalage horaire, TLS et thread ID, exceptions ; PREVENT_CHILD_FD désactivé explicitement, ne garantit pas non-héritage des fichiers. Les sinks réseau TCP/UDP sur Orbis sont refusés à la compilation (contrat sockets/flags non qualifié #488 et #357). Les autres sinks optionnels non testés ne sont pas annoncés fonctionnels sur console. Aucun log utilisateur ni connexion externe.

Hôte C++17/C++20/CMake compilé et header-only 4/4 deux fois : sink mémoire niveau info et filtrage debug, texte UTF8, timestamp UTC +00:00 exact ; file async locale 5 messages dans l'ordre, sink fichier temporaire choisi explicitement contenu exact et console synthétique. D/R quatre OELF par profil puis relocalisés et permanents, table dynamique #442, libspdlog + libfmt exactes pour profil compilé, libfmt seule pour header-only ; deux refus réseau par profil. Nouveau paquet recette 40b346d SDK1bec123, 103 fichiers H 4892bd7f8b3feec89e2926db647bc30c9779369bd2ac9e3b3844f94cfe37b8c6, D 30afdc9363c7027c5f0d14ec700ce55a5800e38fa96c3b09941a6f01a8eb0f20, R 121816c90bfd7e49f99d0119cd4251e73d458cc08fdc4cc7b44959fb1ac1754e. Les manifestes fmt verrouillés sont ceux du paquet b7fe9cb indiqué dans la section précédente. Aucune exécution PS4 réelle ni substitution consommateur automatique.

## 📄 TinyXML2 statique 11.0.0

Fournisseur XML DOM C++17/PIC sans dépendance XML externe. [Tag officiel](https://github.com/leethomason/tinyxml2/releases/tag/11.0.0) commit 9148bdf719e997d1f474be6bcc7943881046dba1 (non signé selon API), archive/notice licence zlib verrouillées. Backport produit du [commit amont a737ecb](https://github.com/leethomason/tinyxml2/commit/a737ecb2cbb56860f3f5ef8436958def84667995) vérifié signé par API : SHA-256 du patch exact CRLF 8b8d2473d8249ab86d8248d60cc4a3932f2f26d03baf479b38a9f753b979e5c7, application sans fuzz. Version reste 11.0.0, aucune nouvelle version amont revendiquée. Aucun test de reproduction de vulnérabilité importé/exécuté ; pas d'attestation générale de sécurité.

```bash
./toolchain/build-tinyxml2.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-tinyxml2.sh "$MODE" "$OUTPUT"
./toolchain/test-tinyxml2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

CMake : importer tinyxml2 11.0.0 EXACT CONFIG depuis le seul préfixe et lier tinyxml2::tinyxml2 ; succès explicite du config et profil H/D/R contrôlé. PC tinyxml2 relocalisé, _FILE_OFFSET_BITS=64 et TINYXML2_DEBUG uniquement en Debug, mêmes définitions que CMake. Pas de chargeur de ressources réseau, lecture fichier choisie explicitement par l'appelant.

H/D/R C++17/C++20/CMake 3/3 initial, relocalisé et permanent. Hôte : DOM, attribut 64 bits, texte Unicode et références numériques valides, sérialisation mémoire/fichier synthétique et erreur syntaxique ordinaire. Six OELF D/R à chaque étape, segments et section dynamique contrôlés, refus du mauvais profil ; aucune exécution cible ni donnée utilisateur. Préfixes immuables 7c0f2b57d sur SDK 1bec123, 13 fichiers chaque : manifestes H 1c2ec9bfa37e9c3010a60cea6b59d3cb3634338b91ba6801fef967edaea309e6, D 5471dfa55e145009f8ee8e778db4eabb9e55e41990ffbfb11e808a86b3f0eca7, R 9e30de5df38072ba94ef86b8fc60bef856f2291c5d21dc433153f07228e3a6cc.

## 📄 TinyXML legacy statique 2.6.2

Fournisseur historique C++17/PIC pour compatibilité ABI STL (TIXML_USE_STL défini par en-tête du repack). Dernière [version originale 2.6.2 (2011)](https://sourceforge.net/projects/tinyxml/files/tinyxml/2.6.2/) ; [source repack officielle 2.6.2_2](https://mirrors.kodi.tv/build-deps/sources/tinyxml-2.6.2_2.tar.gz) épinglée, SHA256 8164c9ad48b9028667768a584d62f7760cfbfb90d0dd6214ad174403058da10c conforme header du miroir et SHA512 conforme [lock public exact](https://github.com/xbmc/xbmc/blob/50b57989949caa1ce8059e44f1d003c09a4d254a/tools/depends/target/tinyxml/Makefile). Aucune signature établie. Extraction sélective des quatre unités source, deux headers et README, hashes vérifiés ; pas de fixture/metadata AppleDouble. Zlib license conservée dans headers et notice exacte. Aucun changement de code amont ; ce profil legacy ne constitue pas un parseur moderne maintenu ou une garantie de sécurité. Pour nouveaux projets préférer TinyXML2.

```bash
./toolchain/build-tinyxml.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-tinyxml.sh "$MODE" "$OUTPUT"
./toolchain/test-tinyxml.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$TINYXML2_PREFIX" "$CREATE_FSELF"
```

PC tinyxml exact 2.6.2 et bibliothèque libtinyxml.a ; CMake find_package(tinyxml 2.6.2 EXACT CONFIG REQUIRED PATHS prefix NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH) puis tinyxml::tinyxml, vérifier tinyxml_ARCHIVE_VERSION=2.6.2_2. Pas de dépendance TinyXML2 dans le profil legacy ; le témoin paire vérifie les deux API distinctes dans un seul consommateur. Mauvais profil et fournisseur concurrent refusés.

H/D/R C++17/C++20/CMake legacy et paire 4/4 initial, relocalisé et permanent. Hôte : DOM STL, entier/double/attribut absent, texte Unicode é et référence numérique valide emoji, CDATA, insertion, print/relecture et fichier synthétique temporaire. Paire TinyXML2 #491 exacte parsing même mire et coexistence; relocalisation complète des deux fournisseurs. Huit OELF D/R par phase (segments et section dynamique contrôlées), quatre objets de source seulement. Aucun test PS4 réel ni test d'exploitation. Préfixes immuables 429b3ec SDK1bec123, onze fichiers chacun H 863d7e4e5c4161cc96c2fb6076829932f512ea8264224e0549db125024133437, D 286adb4a211aaffb23b8188364602beb573c49c6c3b38268e3364c144d4422a5, R b19d5859f316d14263c19b8bd18854310e701102121ad37065e4ce6a35c39a6d.

## 🔎 PCRE2 statique 10.50 — Unicode sans JIT

Fournisseur générique C/PIC, largeur 8/16/32 et POSIX, interpréteur Unicode uniquement. [Release officielle 10.50](https://github.com/PCRE2Project/pcre2/releases/tag/pcre2-10.50) : archive et signature SHA exacts, tag signé et archive VALIDSIG BACF71F10404D5761C09D392021DE40BFB63B406 (primaire A95536204A3BB489715231282A98E77EB6F24CA8, clé Ubuntu keyserver, confiance locale non certifiée), licence BSD-3-Clause avec exception PCRE2 et notice scripts CMake conservées. Aucune activation JIT, mémoire exécutable, fuzz, grep ou outil de commande cible. Pas de dépendance externe système.

```bash
./toolchain/build-pcre2.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-pcre2.sh "$MODE" "$OUTPUT"
./toolchain/test-pcre2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

PC libpcre2-8, libpcre2-16, libpcre2-32, libpcre2-posix relocalisés et PCRE2_STATIC ; pcre2-config local au préfixe, sans rpath. CMake : PCRE2_USE_STATIC_LIBS ON, importer PCRE2 10.50.0 EXACT CONFIG depuis préfixe exact, utiliser PCRE2::8BIT, PCRE2::16BIT, PCRE2::32BIT, PCRE2::POSIX à la demande. Le PC/version d'API est 10.50 ; CMake annonce 10.50.0. Profil incompatible ou fournisseur concurrent refusé. Migration historique 10.47 à vérifier (contrat callout amont modifié, erreurs utilisateur <= -1000) ; aucune migration implicite.

H/D/R C/C++/CMake 3/3 initial, relocalisé et permanent. Hôte : lettre BMP et supplémentaire, captures et offsets UTF8/16/32 exacts, NOMATCH ordinaire, POSIX groupe, CONFIG_UNICODE=1 et CONFIG_JIT=0. Cache/build config confirme JIT absent et aucune référence undefined mmap/mprotect/memfd_create/shm_open dans les quatre archives H/D/R. Six OELF D/R par étape (segments et section dynamique contrôlées), refus profil cible sur hôte. Aucun test de reproduction de vulnérabilité ni test PS4 réel. Préfixes immuables 0a31024 sur SDK1bec123, 261 fichiers chacun : manifestes H 8c415ad2fbfe076cc46731320418af46185b65222af1c9c1bcbcb2749b8f14cb, D d1548c1687546f67bfbb6458e02791e63c104fa771bc360e588fe4a2ed15c59f, R 27b89e96a9e0f1e8da6a80a129bcbfbf089a0ba4af7c40190714ccb1b97f315a.

## 📦 LZO statique 2.10

Fournisseur générique C/PIC de compression LZO, [source officielle](https://www.oberhumer.com/opensource/lzo/) version 2.10, SHA1 publié vérifié et SHA256 épinglé, aucune signature disponible. Correctif produit LZO1F safe publié sur le même site (crédit XananasX7 et David Korczynski), SHA256 du diff exact e4267ec881724191c66c57113582a74ff7303f1e2690389ad74752357eb9d586, application sans fuzz. Version reste 2.10. Patch CMake distinct : compatibilité actuelle et options programmes/docs OFF, pas d'exemple/test cible. Licence GPL-2.0-or-later, COPYING et AUTHORS conservés ; toute redistribution statique doit respecter les termes applicables (source correspondante, licence). Aucun binaire publié par ce lot.

```bash
./toolchain/build-lzo.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-lzo.sh "$MODE" "$OUTPUT"
./toolchain/test-lzo.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

PC lzo2 exact 2.10, en-têtes include/lzo canoniques et les deux chemins include/lzo et include dans Cflags. CMake : find_package(LZO 2.10 EXACT CONFIG REQUIRED PATHS prefix NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH) et LZO::LZO ; profils incompatibles et fournisseurs concurrents refusés. Aucun fallback hôte, dépendance externe ou programme installé.

H/D/R C/C++/CMake 3/3 initial, relocalisé et permanent. Hôte : données synthétiques originales 2048 octets, LZO1X-1 312 octets, LZO1X-999 213, LZO1F-1 273 ; décompression safe et Adler32/contenu exacts. Six OELF D/R par étape (segments et section dynamique contrôlées), refus profil cible par projet hôte. Aucun test de reproduction de vulnérabilité ou test PS4 réel, pas une assurance de sécurité générale. Préfixes immuables adbe4a4, SDK1bec123, 24 fichiers chacun : manifestes H ead2bac4bf3c402539362742ad6f2edbf57e481805ef43ad8296e8a9fbdaf087, D ec1e0842d3b5272baf858e67d8421564eeaca262225f9543923861534d48dd2f, R a44f367c5e1a57eac4863d90e5ec33f9c02480b45e8ee0ea6314e7cab3815588.

## 🔤 fstrcmp statique 0.7.D001

Fournisseur générique C/PIC de comparaison approximative (chaînes, octets, unités wchar natives, conversion locale). Dernière [source amont 0.7.D001](https://fstrcmp.sourceforge.net/) : 394845 octets et SHA256 e4018e850f80700acee8da296e56e15b1eef711ab15157e542e7d7e1237c3476 conforme au [distinfo officiel FreeBSD](https://github.com/freebsd/freebsd-ports/blob/main/devel/fstrcmp/distinfo), SHA512 verrouillé, aucune signature établie. Patch build [LT_INIT amont](https://github.com/xbmc/xbmc/blob/d686683/tools/depends/target/fstrcmp/01-use-lt-init.patch) exact, Autoconf 2.72 et Libtool 2.5.4. Licence GPL3+ globale, certains fichiers LGPL3+ conservent leurs avis ; distribution statique sous termes applicables, aucune publication binaire.

Patch produit local : les quatre moteurs de comparaison n'utilisent plus le buffer de diagonales statique explicitement non thread-safe, mais une allocation par appel libérée après calcul ; évite état partagé entre appels, coût d'allocation modéré à mesurer. Vérifications des indices et multiplications (erreur visible), allocation downcase vérifiée, résultat entier de deux chaînes vides corrigé à FSTRCMPI_IDENTICAL (10000). API et algorithme inchangés, pas de test de reproduction de vulnérabilité. Les fonctions de comparaison sont réentrantes à locale stable ; cela n'atteste pas les fonctions auxiliaires globales ni un changement de locale concurrent. wchar16 Orbis compare des unités UTF16, wchar32 hôte des unités natives ; fstrcoll utilise mbstowcs libc/locale, échoue via résultat négatif si conversion échoue. Aucune promesse de collation Unicode, de disponibilité locale C.UTF-8 ou de conversion supplémentaire Orbis réelle.

```bash
./toolchain/build-fstrcmp.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-fstrcmp.sh "$MODE" "$OUTPUT"
./toolchain/test-fstrcmp.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

Archive exactement 17 unités amont (pas d'objet SDK/startup), .la non relocalisable non exporté, PC fstrcmp 0.7.D001, CMake find_package(fstrcmp 0.7 EXACT CONFIG REQUIRED PATHS prefix NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH) et fstrcmp::fstrcmp ; vérifier fstrcmp_UPSTREAM_VERSION=0.7.D001 (CMake version numérique). Mauvais profil et fournisseur concurrent refusés.

H/D/R C/C++/CMake 3/3 initial, relocalisé et permanent. Hôte : scores identique/partiel/vides, octets avec NUL, casse ASCII, wchar BMP/supplémentaire, locale C fixe et quatre threads x200 comparaisons ordinaires ; C.UTF-8 explicitement choisi puis comparaison é/été, aucune mutation concurrente de locale. Les archives ne contiennent plus les anciens symboles buffer/bufmax ; six OELF D/R par étape (segments et section dynamique contrôlées), aucun test console. Préfixes immuables f01e86e, SDK1bec123, 11 fichiers chacun : manifestes H 0cd04a1f405511aa27996979ebdd62fd64fe8c9cf6d58e0179807c68c43de920, D 88d84b2ec89e238d53da4c261687568f4c1e88abd58054946ae957b10f2cb83e, R f34a48525e103169f9012ff5e7c91b88fcd66177818a41b19cc96e102ed2a7d0.

## 🧱 FlatBuffers 26.12.11 — flatc hôte et runtime C++ assortis

[Release officielle v26.12.11](https://github.com/google/flatbuffers/releases/tag/v26.12.11), tag annoté non signé 3e3c9f77c0faa1116c93b87c7083d68c014b0c8c, commit 2dd7856f43061de02fae4f41470149fe108dd1b8 signature API valide. Codeload SHA256 ae125a4cb59906cedcae581d6f52ed6ca9dea8f4becbc9ba139fe90c2af57184, licence Apache-2.0 conservée. flatc construit hôte depuis source LLVM22 C++17, sans téléchargement/emploi de binaire de release. Hôte : flatc et parser IDL/JSON statique, locale indépendante vérifiée à la compilation. Cible : 32 en-têtes identiques à hôte, runtime binaire en-têtes uniquement, pas de parser IDL/JSON ni outil cible. Le parser cible nécessite une qualification distincte des primitives locale/FS ; ne pas assimiler disponibilité de l'en-tête idl.h à liaison d'un parser.

```bash
./toolchain/build-flatbuffers.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-flatbuffers.sh "$MODE" "$OUTPUT"
./toolchain/test-flatbuffers.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$HOST_PREFIX" "$CREATE_FSELF"
```

PC flatbuffers et flatbuffers-headers exacts 26.12.11 ; hôte flatbuffers lie parser statique, cible sans Libs, headers explicites dans tous les cas. CMake runtime : find_package(flatbuffers 26.12.11 EXACT CONFIG REQUIRED PATHS prefix NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH) et flatbuffers::flatbuffers (statique hôte, interface cible) ou flatbuffers::flatbuffers_header_only. Aucune découverte de flatc par PATH. Pour générer sur cible depuis hôte, définir racine absolue et SHA du manifeste exact :

```cmake
set(FLATBUFFERS_HOST_ROOT "/chemin/flatbuffers/host")
set(FLATBUFFERS_HOST_MANIFEST_SHA256 "666fb2ce552de6b3679f27627e5303c421850795a42c0e1f256660b8f60c5bbd")
find_package(flatbuffers 26.12.11 EXACT CONFIG REQUIRED PATHS "${FLATBUFFERS_TARGET_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
# flatbuffers::flatc et helpers amont disponibles si hôte exact.
```

L'import vérifie profil, manifeste, hash de flatc et --version ; sans hôte explicite, runtime seulement. Toute migration depuis une version historique doit régénérer les schémas avec le même flatc et les en-têtes exacts (static_assert généré) sans remplacer silencieusement le format consommateur. ABI/format produit à requalifier par application.

H/D/R C++17/C++20/CMake 3/3 initial, relocalisé et permanent. Deux générations identiques header et binary synthétique 88 octets SHA 83b5c3408894a0b997b3446584a508995d82bad140e811156bda134108366d22 ; troisième génération par CMake identique. Hôte : entier64 >2^53, texte UTF8, valeurs exactes, objet et FlexBuffers, parser JSON→binaire→JSON→binaire et vérification des données. D/R six OELF par phase, aucun parser hôte lié ; runtime sans générateur accepté, mauvais profil/manifeste refusé. Aucun test console ni test adversarial. Préfixes immuables 25f5297, SDK1bec123 : H 47 fichiers manifeste 666fb2ce552de6b3679f27627e5303c421850795a42c0e1f256660b8f60c5bbd, flatc SHA e553ee35a97f8b9954a6b85f02ea07aab0a1fb6d8ef7264575681c611d5219c4 ; D/R 41 fichiers, D 1c09d696d1d02f1f73b314818d58ac3469748b24b6ff179b90d1564afe8438de, R 76439a131a2a6b8385b84a838f870a2a6e12456242ded7b2e43c8281b6de789e.

## 🖼️ libjpeg-turbo statique 3.2.2 — JPEG et TurboJPEG SIMD

[Source officielle 3.2.2](https://github.com/libjpeg-turbo/libjpeg-turbo/releases/tag/3.2.2), archive/digest/signature exacts, GPG VALIDSIG 0338C8D8D9FDA62CF9C421BD7EC2DBB6F4DBF434 (clé officielle projet). Notices IJG, BSD-3-Clause et composants internes conservées. Profil PIC, libjpeg API/ABI v6b (JPEG_LIB_VERSION=62), TurboJPEG API 3.2 (macro 3002000 distincte de la version release 3002002), arithmetic enc/dec, 8/12/16 échantillons, NASM3.01 ELF64 x86_64 SIMD dispatch runtime (ne présume pas support AVX2 Jaguar), build string déterministe 20261217. Aucun CLI/test upstream/fuzz cible.

TurboJPEG conserve son libspng0.7.4 privé adapté et préfixé ljt_spng_* : le mode system SPNG amont est expérimental et ne garantit pas les mêmes correctifs ; aucun symbole spng_* générique exporté ni archive PNG autonome dupliquée. En revanche zlib1.4 vient obligatoirement du Kit, aucune implémentation zlib intégrée dans les deux archives ; dépendance exacte attestée (archive et deux headers). JPEG seul ne lie ni zlib ni TurboJPEG ; TurboJPEG contient le moteur JPEG selon architecture amont et ne requiert pas une seconde archive libjpeg. Les deux API peuvent aussi être liées ensemble dans l'ordre testé, ne pas appliquer --whole-archive aux deux.

```bash
zlib_args=()
if [ "$MODE" = host ]; then zlib_args+=("$ZLIB_PREFIX"); fi
./toolchain/build-libjpeg-turbo.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT" "${zlib_args[@]}"
./toolchain/package-libjpeg-turbo.sh "$MODE" "$OUTPUT" "$ZLIB_PREFIX"
./toolchain/test-libjpeg-turbo.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$ZLIB_PREFIX" "$CREATE_FSELF"
```

Cible ZLIB_PREFIX=$SDK, hôte fournisseur zlib1.4 exact (manifeste 12b4f40f8f69d10a7918c72d42a4e028ecb4332d43d3ad20eb9c6033052b482b, six fichiers, copie permanente identique #402). PC libjpeg et libturbojpeg exacts 3.2.2 ; seulement libturbojpeg Requires.private zlib=1.4. CMake : LIBJPEG_TURBO_ZLIB_LIBRARY et LIBJPEG_TURBO_ZLIB_HEADER_DIR absolus ; find_package(libjpeg-turbo 3.2.2 EXACT CONFIG REQUIRED PATHS prefix NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH), cibles libjpeg-turbo::jpeg-static et libjpeg-turbo::turbojpeg-static. Mauvais profil/dépendance et fournisseur concurrent refusés.

H/D/R cinq sondes (C/C++/CMake mixtes, JPEG seul, TurboJPEG seul) initiales, relocalisées et permanentes RC0. Hôte dispatch par défaut, scalaire et SSE2 restrictif : JPEG Huffman/arithmetic gris écart≤2 et TurboJPEG RGB 4:4:4 écart≤5, lossless 8/12/16 330/421/514 octets de JPEG et pixels exacts, PNG RGB original fichier temporaire choisi explicitement SHA c88c71db597432bb86efb1f02b64f25fd3a920b545c8b3b1b0b353c5eabb530d identique. Hôte fermeture relocalisée zlib + JPEG et depuis deux préfixes permanents ; dix OELF D/R par étape (segments et section dynamique contrôlées), archives réellement choisies, absence de zlib dupliqué. Aucun test PS4 réel ni test d'exploitation. Préfixes immuables 7613fef SDK1bec123, 32 fichiers chaque : H 522d296bf0476bde9cca3da1fd694debefefc1224bd352f1cf7ac6001a36a4ba, D 9b1e25a090cdfa7b778e32acb762dcaef521a597165212f6f7f281c771de3e51, R e96e2848d50e56d2c4f07266f47ff03d81d87b7c45c883e653d1c2d93de5935f.

## 🖼️ WebP statique 1.6.0 — image, animation et SharpYUV

[Source officielle WebP 1.6.0](https://storage.googleapis.com/downloads.webmproject.org/releases/webp/index.html), SHA256 e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564, signature GPG VALIDSIG 6B0E6B70976DE303EDF2F601F9C3D6BDB8232B5D (clé WebP release via keyserver, empreinte corroborée historique packaging, confiance locale non certifiée). COPYING BSD, PATENTS et AUTHORS conservés. Profil PIC, encode/decode, near-lossless et couleurs16, mux/demux/animation, SharpYUV séparé (aucune duplication), SIMD SSE2/SSE4.1/AVX2 dispatch runtime et threads compilés dans les trois modes. Aucune présomption AVX2/Jaguar, utilisation réelle des primitives ou performance console. Pas d'outil/extras/image provider système, OpenGL explicitement hors profil, pas d'essai de vulnérabilité.

```bash
./toolchain/build-libwebp.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-libwebp.sh "$MODE" "$OUTPUT"
./toolchain/test-libwebp.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

PC libwebp, libwebpdecoder, libwebpdemux, libwebpmux, libsharpyuv exacts 1.6.0, transitive versions fermées. CMake find_package(WebP 1.6.0 EXACT CONFIG REQUIRED PATHS prefix NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH) : WebP::webp, WebP::webpdecoder (alternative decode-only, ne pas lier en plus du codec complet), WebP::webpdemux, WebP::webpmux (alias du nom upstream WebP::libwebpmux), WebP::sharpyuv. Valeur WebP_LIBRARIES = WebP::webp ; les autres capacités se choisissent explicitement, pas de liste d'archives nues. SharpYUV utilise réellement pthread_mutex_lock ; export CMake et PC corrigé pour déclarer Threads::Threads / -pthread même si glibc l'expose implicitement. Mauvais profil et fournisseur concurrent refusés.

H/D/R sept sondes C/C++/CMake (codec complet, decoder et SharpYUV autonomes) initiales, relocalisées et permanentes RC0. Hôte : mire originale 2x2 WebP 62 octets SHA22d551634b18aa9c6ff2b19e2e8a586054988b622efa115fc8a7068f8d8da74c, RGBA 32×24 lossless pixels/alpha exacts et lossy écart≤10, SharpYUV gris 128±1, XMP synthétique roundtrip, animation deux frames exactes 100/250 ms, loop3 et reset/rejeu. Threads configurés dans les API ; leur activité effective sur ces petites mires et la performance ne sont pas attestées. Quatorze OELF D/R par phase (segments et section dynamique contrôlées) et fermeture archive exacte sans decoder dupliqué. Aucun test PS4 réel ni test adversarial. Préfixes immuables f099fb8 SDK1bec123, 29 fichiers chacun H ca86a5d08f17d19e4dd1caba25c0ee70f94aeed837a46f8c8ed8b2cc86916e87, D f51b47989aafe51067c791c5d7ef26aaffa6a161b641945e88e74e055560ea8d, R 0958397cf0376e5e0d3dfd6ee4fe376a8184d536ed47441aff9d19a7d999c722.

## 🖼️ LibTIFF statique 4.7.2 — C/C++, codecs et BigTIFF

Le [verrou](../toolchain/libtiff.lock.json) épingle la source TIFF 4.7.2 (signature Even Rouault vérifiée, SHA-256 et licence contrôlés), le SDK 1bec123 et les fournisseurs exacts zlib 1.4, XZ 5.8.5, Zstd 1.6.0, libjpeg-turbo 3.2.2 et WebP 1.6.0 (SharpYUV inclus). Les manifestes XZ/Zstd D/R historiques restent inchangés et leur compatibilité est bornée par #477. Les profils H/D/R installent libtiff.a, libtiffxx.a, en-têtes et notices ; aucune bibliothèque hôte en cible. Le codec interne, ZIP/PixarLog, JPEG 8/12 (et ancienne lecture JPEG), LZMA/Zstd/WebP sont activés. mmap cible est explicitement désactivé ; LERC/libdeflate/JBIG, outils, OpenGL et exemples ne font pas partie de ce profil.

```bash
toolchain/build-libtiff.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT" "$ZLIB" "$XZ" "$ZSTD" "$JPEG" "$WEBP"
toolchain/package-libtiff.sh "$MODE" "$OUT" "$SDK" "$ZLIB" "$XZ" "$ZSTD" "$JPEG" "$WEBP"
toolchain/test-libtiff.sh "$MODE" "$SDK" "$OUT/prefix" "$ZLIB" "$XZ" "$ZSTD" "$JPEG" "$WEBP" "$CREATE_FSELF"
```

CMake : fixer les cinq racines TIFF_ZLIB_ROOT, TIFF_XZ_ROOT, TIFF_ZSTD_ROOT, TIFF_JPEG_ROOT, TIFF_WEBP_ROOT et importer TIFF 4.7.2 EXACT CONFIG depuis le préfixe. Cibles TIFF::TIFF / TIFF::CXX ; PC libtiff-4 et libtiffxx-4 avec --static et répertoire de recherche fermé. Aucune découverte système ou libm absolue. La vérification contrôle les manifestes, archives et en-têtes exacts. La recette corrige la recherche WebP statique en utilisant son CONFIG exact.

Hôte : 13 images synthétiques mémoire, NONE, PackBits, LZW, Deflate, LZMA, Zstd, WebP sans perte, JPEG RGB 8/gray 12 (tolérance 4), CCITT 3/4, PixarLog (tolérance 3), BigTIFF ; stream C++ Zstd exact. C/C++/CMake 5/5 par profil initial, relocalisé avec fermeture, puis permanent ; mauvais profil/fournisseur refusé, segments et dynamique des dix OELF contrôlés à chaque phase. Aucun test PS4 réel ni fichier utilisateur.

Paquet permanent `ps4-kit-libtiff/dc96b6edea1780157951b825d38ee4662db416c7/{host,debug,release}`, 17 fichiers par profil ; manifestes SHA-256 H `9471d0bf89be7c1d23f570b78d85966c76e0b7731b2b483fcfa53320a44df4e6`, D `e9913513db83e1ba4a32584cddd15c0738c07095c88a89c114d63d386a913997`, R `dcd8467662307b7a2939716304fd8ca49f46cc3292fa2f6cc3719220a93f7dae`. SDK et anciens paquets non modifiés ; aucune migration implicite de consommateur.

### 🗺️ Profil TIFF riche avec LERC et libdeflate

#512 conserve la source et la fermeture précédente, ajoute les fournisseurs [LERC 4.3.1](#-lerc-statique-431--compression-raster-numérique) et [libdeflate 1.27](#-libdeflate-statique-127) par leurs manifestes H/D/R exacts. L'ancienne recette accepte toujours les cinq racines de base ; ajouter à la fin de chaque commande les deux racines supplémentaires `"$LERC" "$LIBDEFLATE"` sélectionne et vérifie le nouveau profil. CMake : `TIFF_FEATURE_PROFILE=rich`, `TIFF_LERC_ROOT` et `TIFF_LIBDEFLATE_ROOT` explicites ; sélection riche implicite refusée. PC libtiff-4 et libtiffxx-4 restent à 4.7.2, utiliser exclusivement le préfixe du profil voulu avec les sept fournisseurs exacts, `--static`. Fermeture C++ LERC explicitement propagée : libc++/libc++abi du SDK tracées, aucune libstdc++ en cible.

Hôte : les treize scénarios de base et stream C++ restent réussis, plus trois TIFF LERC RGB exacts sans compression additionnelle / Deflate / Zstd (909/475/471 octets, paramètres relus), raster LERC flottant Zstd 378 octets et erreur max 0,009870 ≤ 0,01, Deflate explicite zlib et libdeflate. Les wrappers du témoin comptent zéro appel libdeflate avec zlib, un appel compression et un appel décompression avec libdeflate sur strip complet. L'amont peut utiliser zlib pour les opérations partielles, niveau 0 ou capacité insuffisante ; ne pas assimiler activation à accélération de toutes les opérations. Aucune mesure PS4. JBIG reste désactivé.

H/D/R cinq sondes chacune depuis construction, fermeture relocalisée et permanent ; dix OELF D/R par phase, anciennes archives core revalidées 5/5 H/D/R sans mutation. Paquet riche `ps4-kit-libtiff-rich/6f3d87d3f7cf513e438b38a8a0694af14d675c16/{host,debug,release}`, 18 fichiers par profil ; manifestes H `e5af230cdebbb20e1ca3f78fa10f3c9cb1a11d095775a5936f170f08bbc37802`, D `8304b39d1cda2ef57c78d60d4bfa024ec8bd329a2c6de756a30a2617e91ec553`, R `860e48f7d9df887fcd47e16220d0c83660b3136efd700b9a1d5ec3cafe5962dd`. SDK et paquet core immuables, aucune migration consommateur automatique.

## 🎧 TagLib statique 2.3.2

Fournisseur générique métadonnées audio C++17 et binding C, release officielle v2.3.2 SHA publié 3ca2d8afaa7f1cf7f6ed10e511ebc368bfacd6dcaa3dbfa690b89e502e8963dc, tag signé vérifié par API officielle. Notices LGPL2.1/MPL1.1 ; en redistribution statique respecter les obligations relatives aux sources et possibilités de reliaison. Aucun binaire publié. UtfCpp4.2.1 header-only exact et zlib1.4 unique verrouillés. Tous les formats WITH_* amont activés, binding C statique ; tests hôtes ci-dessous ne prétendent pas qualifier tous les formats.

```bash
./toolchain/build-taglib.sh "$MODE" "$SDK" "$TAGLIB_ARCHIVE" "$UTFCPP_PREFIX" "$ZLIB_PREFIX" "$OUTPUT"
./toolchain/package-taglib.sh "$MODE" "$OUTPUT" "$UTFCPP_PREFIX" "$ZLIB_PREFIX"
./toolchain/test-taglib.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$UTFCPP_PREFIX" "$ZLIB_PREFIX" "$CREATE_FSELF"
# Hôte : ajouter le dossier synthétique silence.wav/.flac/.mp3, puis FFMPEG.
./toolchain/test-taglib-compressed.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$ZLIB_PREFIX" "$CREATE_FSELF"
```

CMake : fixer TAGLIB_ZLIB_ROOT et TAGLIB_UTFCPP_ROOT, puis importer TagLib 2.3.2 EXACT CONFIG depuis le préfixe exact ; cibles TagLib::tag et TagLib::tag_c (lier le binding C avec le driver C++). PC exact taglib/taglib_c, `--static`, zlib résolue vers l'archive exacte. `taglib-config --libs` requiert TAGLIB_ZLIB_ROOT explicite et vérifie les trois empreintes. CMake, PC et taglib-config relocalisables.

Hôte C++17/C++20/C API et CMake C/C++ 5/5 deux fois, écriture/lecture Unicode et piste WAV/FLAC/MP3 silencieux (durées 200/200/240ms, mono 48000Hz, PCM décodé préservé SHA 17744bb6a4ed1d9d51d85d7eb645cde30352530d494233c434027f9e3193bae4). Témoins silencieux produits par FFmpeg depuis anullsrc, aucun contenu protégé ni média utilisateur. Témoin séparé ID3v2.4 valide TIT2 zlib compressé 42 octets et texte exact ; D/R deux OELF supplémentaires. D/R dix OELF puis dix depuis préfixes relocalisés, traces exactes de tag/tag_c/zlib. 149 fichiers/profil H 7bd8abf2d1c2ef1fd56be8466d10022b186aa36efecc8148bcf60d6dad026901 D db90752ac7c9a8a754c09f99c1fd2bb60516021797ba2743cbf17107d2eb2b20 R 0e42d88cdbf19b2e333726584ecbd454ee37b3459ac50fbcf7fe08125647ca96.

> [!WARNING]
> Sur les cinq témoins principaux OELF Debug (avant et après relocation), llvm-readelf avertit SHT_DYNAMIC/PT_DYNAMIC ; le témoin ID3 séparé et Release ne présentent pas cet avertissement. Il apparaît après conversion create-fself, alors que l'ELF d'entrée ne comporte pas cet avertissement et le vérificateur de segments RW renvoie 0. Anomalie outillage #437 corrigée dans un candidat séparé, D/R revalidés sans avertissement. La qualification porte sur les archives et liaisons, pas l'exécution console.

## 🎨 Little CMS statique 2.20 (ICC)

Fournisseur générique MIT, stable officielle verrouillée (digest officiel, commit non signé). Core statique avec threads exigés et SSE2 selon sonde du compilateur, outils et plugins GPL non exportés. Profils ICC générables en mémoire ; aucune configuration écran/application ni décision HDR dans le Kit.

La sérialisation des unités wchar choisit la largeur effective du type, plutôt que WCHAR_MAX provenant de la libc ; Orbis wchar_t 16-bit unsigned, hôte Linux wchar_t 32-bit signé. Le SDK historique 5b55519 avait une incohérence d'en-tête (WCHAR_MAX=4294967295, compilateur=65535) corrigée dans le nouvel export #463. La conversion UTF8→UTF16 corrige le calcul de l'unité haute surrogate. #464 corrige la sérialisation MLU wchar32 : les longueurs et offsets ICC correspondent aux unités UTF16 réelles, avec une table de correspondance des limites du pool à la lecture qui préserve les références partagées et suffixes. Le chemin wchar16 natif et les autres types ICC ne sont pas modifiés par cette correction. [Problème amont](https://github.com/mm2/Little-CMS/issues/180) encore ouvert ; aucun correctif publié upstream.

LLVM22 optimisait également mywcslen en appel libc wcslen sur Release ; le témoin hôte short-wchar a démontré une troncature de moitié (libc native wchar32). LCMS seul désactive ce builtin pour conserver ses boucles internes ; aucune modification d'ABI ou libc globale, aucune référence wcslen dans les archives H/D/R et wchar16 isolé. Ancien paquet #462 immutable, non retagé.

```bash
./toolchain/build-lcms2.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-lcms2.sh "$MODE" "$OUTPUT"
./toolchain/test-lcms2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig" pkg-config --static --cflags --libs lcms2
```

CMake : `find_package(lcms2 2.20 EXACT CONFIG REQUIRED PATHS "${LCMS2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` et `lcms2::lcms2`, garde de profil et libm symbolique/Threads. Hôte C/C++/CMake 3/3 deux fois : profil ICC original 732 octets créé/sérialisé/relu, trois traductions BMP/non-BMP UTF8/wide et six couleurs RGB-Lab-RGB erreur ≤2. Profil original MLU indépendant avec références partagées/suffixe UTF16, duplication et nouvelle sérialisation exactes. Rejouer le même témoin en wchar16 isolé via le script test-lcms2-short-wchar.sh BUILD_HOST OUTPUT_NEUF, sans libc wide native ; U+1F3B5 reste exact sur les deux largeurs. H/D/R RC0, six OELF D/R puis six depuis préfixes relocalisés et table dynamique #442, 16 fichiers attestés chacun, SDK1bec123, recette a4df7d8. Aucun test PS4 réel ni résultat écran/calibration/HDR. Ce lot ne qualifie pas tous les autres types ICC potentiellement concernés par wchar32.

## 📦 libplist statique 2.9.1

Fournisseur générique C/C++ LGPL (notices COPYING et COPYING.LESSER), source officielle verrouillée, tag/commit non signés et archive SHA officielle. Formats XML, binaire, JSON, OpenStep. API libplist-2.0 et libplist++-2.0, outils/liaisons Cython non exportés. Les tables de hachage exigent getentropy avec résultat vérifiable, aucun sel faible temps/adresse/compteur. Échec de ressources retourne le code API existant PLIST_ERR_NO_MEM pour la sérialisation (pas de changement ABI) ; une accélération de dictionnaire optionnelle peut rester linéaire si le cache n'est pas créé, sans sel prévisible.

```bash
./toolchain/build-libplist.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-libplist.sh "$MODE" "$OUTPUT"
./toolchain/test-libplist.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig" pkg-config --static --cflags --libs libplist++-2.0
```

CMake : `find_package(libplist 2.9.1 EXACT CONFIG REQUIRED PATHS "${LIBPLIST_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` puis `libplist::plist` ou `libplist::plistpp` ; garde de profil et cible exacte. Hôte C/C++/CMake 3/3 deux fois, XML/binaire/JSON/OpenStep Unicode, dictionnaire 520 entrées, C++ copie/serialization ; injection contrôlée EIO de getentropy refuse la sérialisation et sortie NULL. H/D/R RC0, six OELF D/R puis six depuis préfixes relocalisés et table dynamique #442, référence getentropy réelle, 27 fichiers attestés chacun, recette e90d2ec, SDK5b55519. Aucun test PS4 réel ni mesure de performance console.

## 🖼️ libavif statique 1.4.2 — image AV1

[Fournisseur générique](../toolchain/build-libavif.sh), source [officielle AOMedia](https://github.com/AOMediaCodec/libavif/releases/tag/v1.4.2), tag annoté non signé bd32fb4 vers c5240fc, archive SHA-256 `2b645287340ba5a631d268b551dc2d72bd73ac33335962dd36dcdb6d8366921d`. [Verrou](../toolchain/libavif.lock.json) exact (source, licence BSD et notices tierces, profils et SDK1bec123). Deux variantes PIC sans outil, bibliothèque partagée, ni dépendance téléchargée :

| Profil | Encodeur | Décodeur | Usage |
|---|---|---|---|
| full | libaom 3.15.3 | dav1d 1.5.5 | Création et lecture |
| decode | aucun | dav1d 1.5.5 | Lecteur d'images, sans liaison AOM |

La recette utilise l'interface d'encodage AOM uniquement, pas son décodeur ; aucune archive de codec n'est amalgamée dans libavif, fermeture explicite. Conversion interne et sous-ensemble C de mise à l'échelle libyuv fourni par l'amont (notice et auteurs conservés), **pas** de libyuv externe, pas de SharpYUV accéléré, codecs alternatifs et expérimentaux off. Ne pas mélanger ce sous-ensemble avec une autre intégration libyuv sans qualifier la fermeture. Aucune présomption de vitesse sur Jaguar.

```bash
./toolchain/build-libavif.sh "$MODE" full "$SDK" "$AVIF_ARCHIVE" "$AOM_PREFIX" "$DAV1D_PREFIX" "$OUTPUT"
# Ou remplacer full par decode et AOM_PREFIX par -.
./toolchain/make-test-libavif-fixtures.sh "$SDK" "$AVIF_FULL_HOST" "$AOM_HOST" "$DAV1D_HOST" "$FIXTURES"
./toolchain/test-libavif.sh "$MODE" full "$SDK" "$OUTPUT/prefix" "$AOM_PREFIX" "$DAV1D_PREFIX" "$CREATE_FSELF" "$FIXTURES"
# Repaqueter une compilation intègre sans rebuild dans un autre préfixe neuf :
./toolchain/package-libavif.sh "$MODE" full "$SDK" "$AVIF_ARCHIVE" "$AOM_PREFIX" "$DAV1D_PREFIX" "$OUTPUT" "$PREFIX_NEUF"
```

Utiliser le préfixe de même mode et profil, `pkg-config --static --cflags --libs libavif` avec `PKG_CONFIG_LIBDIR` explicitement limité à ces fournisseurs, sans `PKG_CONFIG_PATH`. Pour CMake :

```cmake
set(AVIF_FEATURE_PROFILE decode) # ou full ; ajouter AVIF_AOM_ROOT seulement pour full
set(AVIF_DAV1D_ROOT "${DAV1D_PREFIX}")
find_package(libavif 1.4.2 EXACT CONFIG REQUIRED PATHS "${AVIF_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE avif)
```

Consommer un seul des deux profils qui exportent le même nom. CMake refuse un profil absent/incompatible, un manifeste différent ou une cible importée concurrente (même si le cache contient déjà un chemin) ; la recette vérifie en plus tout fichier de chaque fournisseur. Les obligations de licences AOM/dav1d/libavif sont conservées, aucune distribution binaire.

### 🧪 Qualification

WSL le 28 décembre 2026 : six builds H/D/R des deux profils, 18/18 consommations C/C++/CMake et 18/18 depuis les préfixes relocalisés, 12 OELF D/R par phase (segments, section dynamique, trace exacte des archives). Premiers builds full RC0 ; decode a refusé un chemin vide de fournisseur avant création du build, correction du chemin et RC0. Archives finales identiques octet pour octet après repack séparé (métadonnées CMake renforcées), contrôle natif Kit RC0. Refus CMake de profil manquant, incompatible, manifeste altéré et cache concurrent testés.

Quatre [mires originales](../toolchain/make-test-libavif-fixtures.sh) 32×24 : YUV444 avec alpha à 8/10/12 bits, échantillons exacts et conversions RGBA↔YUV exactes, Exif/XMP originaux intacts (2838/1866/1869 octets) ; YUV420 8 bits (525 octets), plans exacts, conversion RGB écart≤1. Génération répétée et bytes identiques, lecture dans le profil decode réussie, tentative d'encodage renvoie NO_CODEC_AVAILABLE. En-tête invalide refusé. Pas d'animation, ICC, gain map, grande image ou mesure de performances qualifiés ici ; aucun test sur console. Pour SDL2_image, le fournisseur existe désormais mais n'est pas encore intégré à sa recette ou à une application.

Paquets permanents `ps4-kit-libavif/228fd0aefd15fb50a59882279dd06e9ddb09a3d8/{full,decode}/{host,debug,release}`, 13 fichiers recensés chacun ; manifestes SHA-256 :

| Profil | Hôte | Debug | Release |
|---|---|---|---|
| full | `189e788a4aff306de1f2f114756951298695868a9098e45855ddec1f1fa5c618` | `f9dbd6ebe793e5e86045319b89b8451f83fb84a48f6f4bb479033f5a9a5f21ce` | `61ae4c04d0c7e62e9a0fb7b8d5a0cef914bc697941ebf7d2d70d3079cf824ceb` |
| decode | `7a9d74ab55e5db05e7c92a66499f43eaa4eca0e4c368071e02569dcf5afd4137` | `b00ae57498f0f0b97e7bbde5b0fea2a373c80ca1fbfae9f2de72d0803e9d8916` | `31371f9efa531931a9ade3136a4b3228c7b05629b6f7e36edf5c1dc57b004c39` |

Les archives libavif Release hors fermeture sont 408 Kio full et 392 Kio decode ; le profil decode supprime surtout le coût de liaison AOM. SDK actif intact, aucun nouveau manifeste SDK promu. Le verrou SDK est 1bec123, donc c9cef58 exige une qualification explicite de la nouvelle combinaison.

## 📷 LibRaw statique 0.22.3 — photos RAW/DNG

[Fournisseur générique](../toolchain/build-libraw.sh), [source officielle 0.22.3](https://github.com/LibRaw/LibRaw/releases/tag/0.22.3) et archive libraw.org verrouillées dans [libraw.lock.json](../toolchain/libraw.lock.json), tag annoté non signé 75d1532 → cf02d66, archive SHA-256 789f3c33466210a1a0907f747a97c715d21bbf4af712f257fcbbd90111b227e4. Double licence LGPL-2.1 / CDDL-1.0, notices et composants incorporés décrits dans COPYRIGHT ; conserver ces notices et vérifier les obligations de source/reliaison avant redistribution statique. Aucun binaire publié par ce lot.

La recette Autotools amont construit **uniquement libraw_r.a**, profil thread-safe sans OpenMP, exemples ni dépendances externes RawSpeed/DNGSDK, avec JPEG 3.2.2, LCMS2 2.20 et zlib 1.4 exacts. Le configure doit exposer USE_JPEG, USE_JPEG8, USE_ZLIB et USE_LCMS2, les références aux trois bibliothèques restent externes ; aucun amalgame de ces archives. Les deux noms pkg-config libraw/libraw_r désignent le même fichier, pas de deuxième bibliothèque. Le paquet LibRaw ne définit aucun chemin de ressources ou adaptateur applicatif.

```bash
./toolchain/build-libraw.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT" "$JPEG" "$LCMS2" "$ZLIB"
python3 -B ./toolchain/make-test-libraw-dng.py "$DNG" # chemin neuf
./toolchain/test-libraw.sh "$MODE" "$SDK" "$OUT/prefix" "$JPEG" "$LCMS2" "$ZLIB" "$CREATE_FSELF" "$DNG"
```

Utiliser le profil et les manifestes exacts ; pkg-config statique avec PKG_CONFIG_PATH vide et PKG_CONFIG_LIBDIR limité à LibRaw/JPEG/LCMS2/zlib. Pour CMake, définir RAW_JPEG_ROOT, RAW_LCMS2_ROOT, RAW_ZLIB_ROOT et RAW_SDK (cible), puis :

```cmake
find_package(libraw 0.22.3 EXACT CONFIG REQUIRED PATHS "${LIBRAW_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE libraw::libraw)
```

CMake refuse profil, identité de manifestes, zlib ou SDK différent et cible concurrente. Le témoin contrôle les manifestes de tous les fichiers et les archives réellement liées.

Qualification WSL 28 décembre 2026 : recette 63b05668242830b4b4a9c3b745c905ef5684bc8e, SDK c9cef58, H/D/R puis relocation et tests finaux RC0. Le [générateur](../toolchain/make-test-libraw-dng.py) crée une mire DNG originale 64×64 CFA Bayer sans entrée externe (SHA e27463930e4593ad699b476357ead99b0fa129f4015dc1ecb020cca7581b7283) ; ouverture mémoire, dimensions et deux échantillons exacts, développement RGB 8 bits 12288 octets (somme hôte 1717806), métadonnées synthétiques, libération, C/C++/CMake et deux contextes simultanés hôte PASS. Témoin positif hôte ASan/UBSan (appelant instrumenté ; archive LibRaw non instrumentée), aucune prétention de couverture exhaustive. Trois OELF par cible et phase, aucune exécution Orbis. Manifestes SHA-256 : Hôte f41e3687e53d3c6b95618627b23d140370aab01aae6c9f7007fa611c73df7106, Debug f2c1b26719e0a8893eb90ab21c4868a3877ec4bdc5a48415c95651e99db863f1, Release 8a459d422ab53aed99825b0b4a462d957c6f039b8671647d239104d8ad4746ad ; 21 fichiers chacun. Contrôle natif complet RC0. Les autres modèles, formats compressés DNG, gros volumes mémoire et performances restent non qualifiés ; aucun changement SDK actif ni promotion applicative.

## 🗺️ LERC statique 4.3.1 — compression raster numérique

Source [officielle](../toolchain/lerc.lock.json) fixée au commit du tag v4.3.1 (signature du commit vérifiée API et SHA-256 de l'archive), Apache-2.0 LICENSE et NOTICE conservés. API C, implémentation C++17 statique PIC, sans autre bibliothèque codec. SDK1bec123 en cible.

```bash
toolchain/build-lerc.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-lerc.sh "$MODE" "$OUT"
toolchain/test-lerc.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
```

PC `Lerc` 4.3.1, CMake `Lerc::Lerc` CONFIG EXACT avec contrôle de profil, y compris un projet C seul. La fermeture expose explicitement le runtime C++ de l'ABI correspondante : libstdc++ hôte, libc++/libc++abi du SDK en cible (traces exactes vérifiées et aucune libstdc++ cible), plus math. Aucun substitut hôte. Hôte : raster U16 RGB 32×24 avec masque, valeurs valides et masque bit à bit (1054 octets) ; deux bandes flottantes, bornes par bande et erreur max 0,009872 ≤ 0,01 (1712 octets). C/C++/CMake 3/3 par profil, puis relocalisé et permanent ; six OELF D/R par phase, segments et section dynamique contrôlés, mauvais profil refusé. Pas d'exécution cible ni promesse de performance.

Paquet permanent `ps4-kit-lerc/14b75368dc81e7b2ac66567fc6783bde186ce640/{host,debug,release}`, 10 fichiers par profil ; manifestes H `da310c8f6f5894395d770b91ba5d0b778ca9033657ee3222aa4e2bebe7a731dc`, D `bb9d89bd4f8902f69c2d0e7976f2a24b43bbf51fde5a56cc093daf5e5f4ed430`, R `5111cf56c17420b2d086840ea07fed691aadf227678958499358193d8a3b31c1`. Aucun ancien paquet modifié ; intégration dans un profil TIFF enrichi séparée.

## 📦 Libdeflate statique 1.27

Le [verrou](../toolchain/libdeflate.lock.json) fixe l'archive officielle par digest publié et tag vérifié via API, notice MIT, SDK 1bec123. Profil statique PIC, compression/décompression raw DEFLATE, zlib et gzip, dispatch SIMD amont ; aucun programme gzip cible, aucune substitution de zlib SDK. Les bibliothèques peuvent coexister sans doublon de symboles.

```bash
toolchain/build-libdeflate.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-libdeflate.sh "$MODE" "$OUT"
toolchain/test-libdeflate.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
toolchain/test-libdeflate-zlib.sh "$MODE" "$SDK" "$OUT/prefix" "$ZLIB" "$CREATE_FSELF"
```

PC libdeflate 1.27 et CMake libdeflate::libdeflate_static CONFIG EXACT ; racine fermée et contrôle profil. Hôte : 4096 octets synthétiques, trois formats et niveaux 0/1/6/12, 12 décompressions exactes, checksums CRC32/Adler32 ; interopération avec zlib1.4 exacte dans les deux sens (65 octets compressés dans chaque sens), checksums identiques. H/D/R C/C++/CMake plus coexistence zlib 4/4 par profil, depuis construction, déplacement et préfixe permanent ; 8 OELF D/R par phase, mauvais profil refusé. Exécution et performances sur PS4 inconnues.

Paquet permanent `ps4-kit-libdeflate/7704d0f92788d6188860d218d3d44fba4ae923de/{host,debug,release}`, 11 fichiers par profil ; manifestes H `f96ab239b5aa0513c2a16e823e365ca9b8afaab8ac535b8e5481b5ca70a070a8`, D `db3f021317983423c5883cae2d7942db3b80a5f2eb49b037356a0c92de4d1220`, R `aca671dbf765f8e436d3817e02313f863cd383c251db342df370977f2285c2ab`. Hôte zlib1.4 permanent et SDK cible exacts imposés uniquement au témoin interopération, pas de dépendance de libdeflate elle-même. Aucun SDK actif modifié, aucun test PS4 réel.

## 📦 LZ4 statique 1.12.0

Fournisseur générique BSD2, archive officielle et provenance Sigstore/SLSA vérifiées. Profil statique monothread stable amont ; multithread expérimental non activé, aucun CLI. ABI v1.x conservée, utiliser `LZ4_decompress_safe` et API frame avec checksums ; ne pas choisir les anciennes API fast non bornées. Nouvelle version corrige notamment la compatibilité des marges in-place : recompiler les consommateurs de ces macros avec les en-têtes épinglés.

```bash
./toolchain/build-lz4.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/test-lz4.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig" pkg-config --static --cflags --libs liblz4
```

CMake : `find_package(lz4 1.12.0 EXACT CONFIG REQUIRED PATHS "${LZ4_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` et `LZ4::lz4`. Cible statique exacte et garde de profil. Hôte C/C++/CMake 3/3 deux fois, blocs/HC/dictionnaire et frames liées avec checksums : 140000 octets synthétiques → 2319, décompression exacte. H/D/R RC0 ; six OELF D/R puis six depuis préfixes relocalisés et table dynamique #442, aucune collision de symbole fort avec libarchive #454 et xxHash déjà préfixé par amont. 15 fichiers attestés chacun, SDK 5b55519, recette 9ba81d4. Aucun test PS4 réel ni mesure de performance console.

## 📦 libarchive statique 3.8.12 (archives en lecture)

Paquet BSD générique, sources et signature officielles, notices spécifiques compress et BLAKE2 préservées. Fournisseurs exacts : zlib1.4, bzip2 1.0.8, XZ5.8.5, Zstd1.6.0, Expat2.11.0 (XML XAR en lecture), OpenSSL3.5.10 (digests, PBKDF2), iconv libc. Aucun objet de lancement de processus ; filtre natif indisponible explicite, `archive_read_support_filter_all` enregistre des détecteurs sans garantir la décompression de tous les formats : vérifier individuellement les filtres désirés. LZ4 non activé dans le profil core historique ; LZO, ACL/xattr, écriture XAR et accès matériel non qualifiés ; aucun CLI, repli externe, ni extraction utilisateur. La politique de chemins, liens, limites et extraction reste au consommateur. Les archives protégées/encryptées ne sont pas incluses dans les preuves.

```bash
./toolchain/build-libarchive.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT" "$ZLIB" "$BZIP2" "$XZ" "$ZSTD" "$EXPAT" "$OPENSSL"
./toolchain/package-libarchive.sh "$MODE" "$OUTPUT" "$ZLIB" "$BZIP2" "$XZ" "$ZSTD" "$EXPAT" "$OPENSSL"
./toolchain/test-libarchive.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" "$ZLIB" "$BZIP2" "$XZ" "$ZSTD" "$EXPAT" "$OPENSSL"
```

PC statique explicite, aucune bibliothèque hôte dans la cible ; CMake `LIBARCHIVE_ZLIB_ROOT`, `LIBARCHIVE_BZIP2_ROOT`, `LIBARCHIVE_XZ_ROOT`, `LIBARCHIVE_ZSTD_ROOT`, `LIBARCHIVE_EXPAT_ROOT` et `LIBARCHIVE_OPENSSL_ROOT` exacts, `find_package(LibArchive 3.8.12 EXACT CONFIG REQUIRED PATHS "${LIBARCHIVE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` puis `LibArchive::LibArchive`.

Hôte C/C++/CMake 3/3 deux fois : tar mémoire plain/gzip/bzip2/xz/zstd, ZIP, tar.gz et XAR indépendants synthétisés, texte et EOF exacts, TOC XML et checksum SHA256 pour XAR, diagnostic LZ4 absent. H/D/R crypto/OpenSSL et Expat header réels, six OELF D/R puis six depuis préfixes relocalisés (sept archives exactes, table dynamique #442), aucun lancement de processus. Les adaptations Orbis corrigent les sondes de flags fichiers et évitent ioctl disque FreeBSD indisponible, sans simuler les capacités ni annoncer une extraction console. 64 fichiers attestés chacun, SDK 5b55519, recette bd4b102. Aucun test PS4 réel.

### 🔧 Profil libarchive avec LZ4 1.12.0

Même recette que le profil core ; passer un dernier argument explicite `"$LZ4_PREFIX"` aux trois scripts build/package/test ci-dessus. LZ4 réellement activé (en-têtes et archive Kit exacts) et fermeture empreinte supplémentaire. En CMake définir `LIBARCHIVE_LZ4_ROOT` ; le PC statique demande désormais liblz4 = 1.12.0. Ne pas mélanger le profil core et le profil LZ4 au sein d'une application. L'ancien paquet core #454 reste immuable.

Hôte C/C++/CMake 3/3 deux fois, tous les témoins historiques plus tar.lz4 mémoire de 173 octets et tar original indépendant compressé avec LZ4F et checksums : fichier temporaire explicite, octets exacts et EOF. Core ancien revalidé 3/3 H sans mutation. D/R six OELF et six après relocation, liaison des huit archives exactes et table dynamique #442, aucun lancement de processus. 65 fichiers attestés chacun, recette edd90d0, SDK5b55519. Les deux profils libarchive et LZ4 fournisseur sont compatibles avec SDK1bec123 uniquement par le [verrou de compatibilité #518](#-compatibilité-bornée-du-correctif-wchar), sans modifier les identités historiques. Aucun test PS4 réel, ni extraction utilisateur, ni performance cible revendiquée.

## 📦 nlohmann/json 3.12.0 (en-têtes C++)

Paquet multi-en-têtes d'origine, source officielle épinglée et signature mainteneur vérifiée, MIT. Aucun binaire artificiel, métadonnées CMake amont et PC relocalisées ; options ABI par défaut explicites (conversions implicites, UDL globaux, diagnostics supplémentaires désactivés). Ne mélanger ni versions ni macros ABI différentes dans la même application.

```bash
./toolchain/build-nlohmann-json.sh "$ARCHIVE" "$OUTPUT"
./toolchain/test-nlohmann-json.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig" pkg-config --cflags nlohmann_json
```

CMake : `find_package(nlohmann_json 3.12.0 EXACT CONFIG REQUIRED PATHS "${JSON_PREFIX}/share/cmake/nlohmann_json" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)`, cible `nlohmann_json::nlohmann_json`. C++17/20 et CMake vérifiés hôte et en liaison Orbis D/R : objets/tableaux, Unicode non ASCII, texte JSON, CBOR et MessagePack, type incorrect et clé absente signalés par exceptions. Hôte 3/3 deux fois ; six OELF D/R puis six depuis préfixe relocalisé, provenance des en-têtes réelle et table dynamique vérifiée. 53 fichiers attestés, manifeste bcac8c038e83080b30dd23701dd062591b89f7ef1ea7b204d67eb9d59e83576c, révision a691d9b. Aucun test PS4 réel ni promotion automatique.

## 📝 libass statique 0.17.5 / rendu ASS riche

Fournisseur générique ASS/SSA, fermeture explicite FreeType2.15.0/HarfBuzz15.2.0/Fontconfig2.18.2 riches, Expat2.11.0, zlib1.4, bzip2, PNG, Brotli, FriBidi1.0.18 (Unicode18) et libunibreak8.0.1 (Unicode17). ASM x86-64 NASM, iconv, Fontconfig et Unibreak doivent tous être activés ; sélection CPU amont par CPUID, aucune ISA AVX2 imposée à Jaguar. Le chemin de configuration Fontconfig est choisi par l'application ; si sa lecture échoue, le fournisseur échoue visiblement sans reprendre la configuration globale. Aucun chemin absolu de source dans les assertions Release après invocation relative, sans désactiver les assertions.

```bash
./toolchain/build-libass.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT" "$FT" "$EXPAT" "$HB" "$ZLIB" "$BZIP2" "$PNG" "$BROTLI" "$FONTCONFIG" "$FRIBIDI" "$UNIBREAK"
./toolchain/package-libass.sh "$MODE" "$OUTPUT"
./toolchain/test-libass.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" "$FT" "$EXPAT" "$HB" "$ZLIB" "$BZIP2" "$PNG" "$BROTLI" "$FONTCONFIG" "$FRIBIDI" "$UNIBREAK"
```

Sélection PC explicite ; lier la fermeture statique en groupe et zlib exact (cycle FT/HB). En CMake, définir `LIBASS_FREETYPE_ROOT`, `LIBASS_EXPAT_ROOT`, `LIBASS_HARFBUZZ_ROOT`, `LIBASS_FONTCONFIG_ROOT`, `LIBASS_FRIBIDI_ROOT`, `LIBASS_LIBUNIBREAK_ROOT` et les racines riches `FREETYPE_*` déjà décrites ; `find_package(libass 0.17.5 EXACT CONFIG REQUIRED PATHS "${LIBASS_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` puis `libass::ass`. Les polices, le cache et le fichier de configuration restent applicatifs.

H/D/R RC0, C/C++/CMake 3/3 deux fois hôte, sous-titre synthétique Latin/Arabe/Hébreu : quatre images, 8300 pixels, somme1484386, aucun rendu avant/après événement. Avec/ sans wrap Unicode, géométrie distincte sur mots à traits d'union. D/R six OELF puis six après relocation, liaison des douze archives exactes et table dynamique validée #442, sans exécution PS4. 19 fichiers attestés par profil, SDK 5b55519, recette a0af84d. Aucun résultat matériel ni mesure performance console revendiqués.

## 🔤 libunibreak statique 8.0.1 / Unicode 17.0.0

Fournisseur sans dépendance de segmentation lignes/mots/graphèmes, source officielle épinglée, notices zlib et Unicode. Version release et PC 8.0.1, API entière 0x0800 (inchangée) ; tables et corpus Unicode17.0.0, indépendamment de la version Unicode de FriBidi. Aucun téléchargement de tables lors du build, aucun alias archive liblinebreak ni .la exporté.

```bash
./toolchain/build-libunibreak.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/test-libunibreak.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig" pkg-config --static --cflags --libs libunibreak
```

En CMake, sélectionner explicitement le préfixe et lier `unibreak::unibreak`, via `find_package(unibreak 8.0.1 EXACT CONFIG REQUIRED PATHS "${UNIBREAK_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)`. Un seul fournisseur par profil.

Hôte : 19338/19338 lignes, 1944/1944 mots, 766/766 graphèmes, 2/2 et 10/10 cas supplémentaires, suite incomplete RC0 ; C/C++/CMake 3/3 deux fois (UTF8/16/32, CJK, accent, séquence emoji jointe). H/D/R : empreintes des sept tables réellement compilées et des cinq corpus identiques ; six OELF D/R puis six depuis préfixes relocalisés, contrôle dynamique avec #442. 14 fichiers attestés par profil, SDK 5b55519, recette 8133b52. Flags natifs SDK seuls en cible (pas de -g -O2 automatique Autoconf) : Debug avec DWARF, Release sans DWARF. Aucun test PS4 réel, préfixes distincts non promus.

## 🔤 FriBidi statique 1.0.18 / Unicode 18.0.0

Fournisseur générique bidirectionnel C sans dépendance, release officielle v1.0.18 SHA publié 1de5e8073d035388b71d0b2d452b1da1f8caeea8a7702997b401fe1b6250727f, tag annoté signé vérifié par API officielle. LGPL-2.1-or-later et notices Unicode conservées ; respecter les obligations relatives aux sources et à la reliaison en redistribution statique. Aucun binaire publié.

Correction de la distribution amont : archive 1.0.18 contient six tables générées et un en-tête Unicode14.0.0 périmés dans lib/, que les inclusions entre guillemets choisissaient avant les sorties Meson Unicode18.0.0. Isoler ces **seuls** sept fichiers dans la sortie de travail (conserver arabic-misc non régénéré) et construire les générateurs natifs avec les vrais contrôles compilateur hôte. Trace Ninja deps vérifie l'inclusion réelle des sept sorties gen.tab, version archive/hôte 18.0.0, pas 14.0.0. Inventaire des sept tables SHA 24f94c9d896892024a1c29aeafa2908bbcea1b4c3f73c91b0fdbc9d88ad41d0a identique H/D/R, sources/corpus Unicode18 SHA cad57f9e7171dde02f41f46408e06383ccbbd9291b4a8de5067537bac953681e.

```bash
./toolchain/build-fribidi.sh "$MODE" "$SDK" "$FRIBIDI_ARCHIVE" "$MESON_SCRIPT" "$OUTPUT"
./toolchain/package-fribidi.sh "$MODE" "$OUTPUT"
./toolchain/test-fribidi.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

CMake `find_package(fribidi 1.0.18 EXACT CONFIG REQUIRED)` depuis le préfixe exact, cible fribidi::fribidi ; PC --static dans liste fermée. Hôte 10/10 tests amont ordinaires, dont BidiTest et BidiCharacterTest Unicode18.0.0 correspondants, aucun fuzzing/stress de profondeur. C/C++/CMake 3/3 deux fois : latin/hébreu/chiffres exacts, arabe RTL, maps inverses et parenthèses. D/R six OELF puis six depuis préfixes relocalisés et SHT_DYNAMIC/PT_DYNAMIC cohérents via candidat #442. 33 fichiers/profil H 66d252306a0eba54961b8dde205695adcab60388dc8f4446e3cb8d612555f1ca, D fc932ff408877d02c4ed79be2e1242e72d0c8b194b27162ddbd16b3cc9dd143a, R 9b25b0e0485b881a19cf5d4e7dd2d6e8283bf48805bb8615e7c0217c557d7749. Aucun test PS4 réel, libass à qualifier séparément.

## 🔑 CrossGUID statique 0.2.3 — UUID v4

Bibliothèque C++17 générique [CrossGUID](https://github.com/graeme-hill/crossguid/tree/ca1bf4b810e2d188d04cb6286f957008ee1b7681), projet 0.2.3 au commit `ca1bf4b` (pas un tag de release). [Verrou source et notice MIT](../toolchain/crossguid.lock.json), archive miroir source exacte et notice vérifiées ; aucun binaire tiers redistribué. Une seule archive `libcrossguid.a` par préfixe isolé H/D/R, même nom en Debug et Release ; PC et CMake relocalisables. L'API est C++ (pas de wrapper C ajouté). Ce composant appartient au Kit car la génération/manipulation d'UUID est indépendante de tout moteur applicatif.

Le [backend opt-in](../toolchain/crossguid-0.2.3-getentropy.patch) est compilé avec `GUID_GETENTROPY` : 16 octets via getentropy (retour 0 obligatoire), bits version 4 et variante RFC, aucune entropie faible ni valeur de repli. En erreur, `xg::newGuid()` lève `std::system_error` (errno conservé ou EIO), l'application décide du traitement ; l'API amont ne porte pas de statut et n'est pas noexcept. Aucune valeur UUID réellement tirée dans les diagnostics. Pas de libuuid cible ni de shim aléatoire applicatif requis. Hôte : même backend pour exercer la politique stricte, autres backends amont inchangés hors activation explicite.

```bash
./toolchain/build-crossguid.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/test-crossguid.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs crossguid
```

```cmake
find_package(crossguid 0.2.3 EXACT CONFIG REQUIRED PATHS "${CROSSGUID_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE crossguid::crossguid)
```

Le profil cible exige le manifeste SDK exact (`PS4_KIT_ROOT` du pilote CMake) ; [témoin des gardes](../toolchain/test-crossguid-guards.sh) accepte trois profils valides et refuse hôte/cible inversé, mode, SDK et en-tête différents. Usage : `test-crossguid-guards.sh "$SDK" "$HOST_PREFIX" "$DEBUG_PREFIX" "$RELEASE_PREFIX"`.

Qualification H/D/R contre SDK c9cef58 : trois liens hôte C++17/C++20/CMake, chacun 1024 UUID v4 (format, variante, aller-retour, unicité observée ; pas une mesure de qualité d'entropie), erreur getentropy EIO injectée sur hôte via double qui ne produit aucun UUID. Six OELF D/R conformes (table dynamique), puis six après relocation, hôte répété. Archive référence getentropy, aucune dépendance getrandom/libuuid. H/D/R 9/9 RC0, cinq refus CMake contrôlés. Paquets immuables recette `225e0929a25b72db714a2ee1283ac05fcf5d8675`, SDK c9cef58 manifeste `3c7613403c28191cb3048b694ef16b672512e534385aa51474cf69486c1eeac9`. Manifestes H `c166d9f527ba5155bc19873adb0fc962081d9784248f3a43a365d41051c98c04` (9 fichiers), D `e45387fa4b35d847d9f5e3d658317eea56b314ab0e1c0f1fb5f96515f89528dd` et R `a7e4c160df42a80bac6439920e38628f2a0df33eb8b790ab4b178decb10f5141` (10 fichiers chacun, manifeste inclus). Pas de promotion SDK, aucun test PS4 réel : le lien ne garantit pas la disponibilité de l'entropie matérielle.

## 🔤 UtfCpp 4.2.1 header-only

Fournisseur générique conversions Unicode C++, commit officiel 3d1ff6dbf54e471c846dff55dda6c8ee10c0ee5c vérifié par GitHub API, archive codeload SHA calculé b118efb8f08732906e0063c2f95610ad9c1179bb8819e5aa5d46efa56368bfc3, BSL1.0 notice c9bff75738922193e67fa726fa225535870d2aa1059f91452c411736284ad566. Un seul paquet indépendant d'architecture, aucun binaire artificiel ni submodule du consommateur.

```bash
./toolchain/build-utfcpp.sh "$UTFCPP_ARCHIVE" "$OUTPUT"
./toolchain/test-utfcpp.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

CMake : `find_package(utf8cpp 4.2.1 EXACT CONFIG REQUIRED)` avec `utf8cpp_DIR` fixé au préfixe exact `share/utf8cpp/cmake`, cible `utf8cpp::utf8cpp` ; PC `pkg-config --cflags utf8cpp` depuis chemin fermé, aucun Libs. Hôte C++17/C++20/CMake 3/3 deux fois, UTF-8/16/32 six points de code avec caractère non-BMP, conversions/itérateurs exacts. D/R six OELF puis six depuis relocalisation du même paquet, chemins réels des headers tracés ; 14 fichiers, manifeste 35ba8b06db99de675916d916b5b638493aa7a267f66f78659d0bf54f84926ca2. Aucun test PS4 réel, TagLib à qualifier séparément.

## 📄 pugixml statique 1.16

Fournisseur XML DOM/XPath C++ générique, release officielle v1.16, commit c8033ce9d039e7f9d134877c363397b3cfe20816 (non signé), SHA256 publié 4cee1ca4aad395170f4c7a07824f3bdd41f28316c6e1e1090a1425b278ec0b4b et notice MIT vérifiée. ABI narrow standard, C++17 statique/PIC, XPath/STL/exceptions actifs, options compact/wchar/charconv désactivées pour conserver le profil standard. Aucune dépendance externe ni téléchargement implicite.

```bash
./toolchain/build-pugixml.sh "$MODE" "$SDK" "$PUGIXML_ARCHIVE" "$OUTPUT"
./toolchain/package-pugixml.sh "$MODE" "$OUTPUT"
./toolchain/test-pugixml.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

Importer `find_package(pugixml 1.16 EXACT CONFIG REQUIRED PATHS "${PUGIXML_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` et la cible `pugixml::pugixml` (statique), ou PC fermé `pkg-config --static --libs --cflags pugixml`. Profil host/debug/release vérifié par CMake. Hôte C++17/C++20/CMake 3/3 deux fois : DOM, XPath avec variable, UTF-8/UTF-16 268 octets, modification et sauvegarde fichier synthétique, document vide refusé. D/R six OELF puis six depuis préfixes relocalisés. 13 fichiers/profil H 5b9952ad2c576b2c05d5bf763bc9c4877d27c39178d419526e6fcf6317cbd153 D 167a353b926adec99713e448114a6503d77c35ae492e0a51ce0ae00f86aa376d R a0bd12cdd56d5b16b7a743eedb9304c680451fb4d97207416dfc11d8886aaeb6. Aucun test PS4 réel ni promotion automatique.

## 📄 libxml2 statique 2.15.4

[Fournisseur XML](../toolchain/build-libxml2.sh) générique ([archive GNOME 2.15.4](https://download.gnome.org/sources/libxml2/2.15/libxml2-2.15.4.tar.xz)), distinct d'Expat. SHA-256 officielle vérifiée 98087fd181d9070724f3fbc65c7377db03038eb92bd882374daff44940138821, signature non vérifiée ; notice MIT et crédits spécifiques conservés. Bibliothèque statique facultative hors SDK actif, LLVM 22/CMake/Ninja.

### 🔒 Contrat entropy et ressources

Le [patch](../toolchain/libxml2-2.15.4-entropy.patch) exige getentropy réel : détection CMake dans unistd.h + sys/random.h (le SDK déclare getentropy en unistd.h), pas de repli temps/adresses en absence de primitive ou ENOSYS. EINTR reste relancé ; autre erreur déclenche l'abandon explicite déjà prévu par amont (fonction globale void xmlInitRandom, aucun faux succès). Ne jamais journaliser le sel. La liaison getentropy Orbis ne prouve pas sa disponibilité réelle ; aucun test de panne système.

CMake FindIconv sous CMAKE_SYSTEM_NAME Generic ne sonde pas libc. La recette vérifie avant configuration le lien C des trois fonctions iconv_open/iconv/iconv_close avec le pilote Orbis et libc.a exacte, puis renseigne le résultat constaté au module CMake. Pas de stub ni bibliothèque hôte cible. Le profil garde XPath, XPointer, XInclude, XML Schema/Relax-NG/Schematron, C14N, HTML, catalogues, SAX1/push/reader/writer, iconv, threads et zlib exact ; ICU et bindings Python non inclus, modules dynamiques désactivés, ancien HTTP amont retiré, TLS comme mécanisme interne de stockage thread-local désactivé (pthreads). Aucun accès réseau automatique revendiqué.

L'application choisit explicitement XML_PARSE_NONET et XML_PARSE_NO_XXE et, si elle autorise un catalogue/XInclude/DTD, fournit une politique de chargeur de ressources locale, bornée et vérifiée. Le chargeur d'application conserve la responsabilité de refuser les ressources non autorisées ; la disponibilité d'un parser n'établit pas l'autorisation de lire un fichier ou une URI.

### 📦 Préfixe et consommation

```bash
# Cible : ZLIB_PREFIX=$SDK, MODE=debug/release.
# Hôte : MODE=host, ZLIB_PREFIX=préfixe hôte qualifié par build-host-zlib.sh.
zlib_args=()
if [ "$MODE" = host ]; then zlib_args+=("$ZLIB_PREFIX"); fi
./toolchain/build-libxml2.sh "$MODE" "$SDK" "$LIBXML2_ARCHIVE" "$OUTPUT" "${zlib_args[@]}"
./toolchain/test-libxml2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" "${zlib_args[@]}"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$ZLIB_PREFIX/lib/pkgconfig"
pkg-config --static --cflags --libs libxml-2.0
```

```cmake
set(LIBXML2_ZLIB_LIBRARY "${SDK}/lib/libz.a")
set(LIBXML2_ZLIB_HEADER_DIR "${SDK}/include")
find_package(LibXml2 2.15.4 EXACT CONFIG REQUIRED PATHS "${LIBXML2_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE LibXml2::LibXml2)
```

Le paquet fournit libxml2.a, headers sous include/libxml2, pkg-config et xml2-config relocalisés, CMake vérifiant le profil et l'identité zlib exacte, manifeste, patch et notice. Depuis #406, `share/libxml2-zlib.identity` fixe version, archive et deux en-têtes (SDK/hôte source 1.4) ; remplace l'ancien fichier `libxml2-zlib.sha256` uniquement dans ce nouveau paquet. Les anciens paquets restent qualifiés pour SDK 1.3/hôte 1.3.1. Les consommateurs XSLT/Blu-ray doivent migrer séparément avec leurs preuves ; aucun retag ni choix implicite. Le script xml2-config renseigne les flags ; choisir l'archive zlib du profil explicitement, plutôt que résoudre un .so hôte. Aucun xmllint, bindings Python ou module dynamique distribué.

### 🧪 Qualification

Le catalogue XML global ne charge plus aucun fichier implicite (ancien chemin de préfixe de build non relocalisable supprimé). Fonction catalogue préservée via API locale explicite ou `XML_CATALOG_FILES` choisi par l'application ; aucun repli sur /etc, HOME ou dossier du build. Les chemins de débogage ne sont pas un catalogue runtime. Le témoin hôte vérifie résolution d'une URN synthétique par API locale et environnement, aucune résolution implicite ni consultation de catalogue système. Le paquet corrigé est distinct du paquet initial et doit être préféré à celui-ci, puis les consommateurs sont reconstruits avec son manifeste.

Sur WSL SDK b72030c / LLVM 22.1.2 : hôte/Debug/Release construits, getentropy référencé dans archive et sonde réelle iconv libc Orbis liée. [Témoin C API](../toolchain/test-libxml2.c) C/C++/CMake 3/3 : XML Unicode synthétique, XPath, validation XSD, sérialisation canonique C14N, writer, XML gzip local. Politique explicite : NO_XXE empêche le chargement du DTD, puis ressource URN synthétique demandée avec chargeur local qui refuse (une demande, une erreur visible XML_IO_EACCES code 1501), aucune I/O externe ni connexion. Les schémas, HTML, XInclude, Schematron et Relax-NG déclarés compilés ne signifient pas une qualification exhaustive ; XSD testé uniquement sur témoin ordinaire. Six OELF D/R puis six depuis préfixes relocalisés (56 fichiers chacun), liens fournisseurs exacts et xml2-config revalidé. Aucun test PS4 réel, pas de test de panne système ou entrée adversariale.

Requalification #406 : SDK 5b55519/zlib 1.4 et zlib hôte source exacts. H/D/R RC0, trois exécutions hôte C/C++/CMake du témoin XML/gzip et catalogue explicite, six OELF puis six depuis préfixes relocalisés, version PC et archive/en-têtes exacts. Refus de l'ancien SDK 1.3 avant liaison (identité différente). 57 fichiers par profil ; manifestes D 9726d6368626ba02dcc826c7832215d5810b5a54c2ac5e566ea98b7e279dbfef et R 050ad15af36dddcd9f60be8420fc0f6036a7abd7c08124bf55cf6de98e5719d8. Aucune modification du catalogue ni des protections de ressources ; aucun test matériel, pas de substitution du fournisseur précédent.

## 🔤 Fontconfig statique 2.18.2

Fournisseur générique facultatif pour la sélection des polices. Source officielle tag 2.18.2, commit a4e25ec391d417e4bca052fbfa5cd7ce5f7fd39e et SHA256 verrouillé ; signature non vérifiée. Meson 1.12.1 épinglé (SHA256 publié PyPI), aucune installation système ni téléchargement implicite. Licence permissive Fontconfig, notice conservée et modèles de configuration fournis sans activation automatique.

**Profil riche final #427.** Même recette et mêmes adaptations d'initialisation explicite, fermeture exacte de la paire FT/HB finale (#425), zlib1.4 unique, BZip2/PNG/Brotli et Expat. Aucun bootstrap accepté. En mode riche, ajouter les cinq racines suivantes aux trois commandes documentées ci-dessous : `"$HB_PREFIX" "$ZLIB_PREFIX" "$BZIP2_PREFIX" "$PNG_PREFIX" "$BROTLI_PREFIX"`. Choisir `FREETYPE_FEATURE_PROFILE=rich-final`, `FREETYPE_HARFBUZZ_ROOT` et les quatre racines FT dépendantes en CMake. En PC, liste fermée de tous préfixes et grouper la liaison statique de la paire FT/HB, remplacer -lz par l'archive exacte. La config/cache applicatifs restent explicites. Le profil autonome d'origine est compatible via son contrat historique attesté (pas de détection implicite).

Hôte C/C++/CMake 3/3 deux fois : deux fontes DejaVu Sans/Serif, sélection U+00E9, cache explicite créé, fichiers inchangés SHA, config fichier et mémoire, refus de démarrage sans config explicite. D/R six OELF puis six depuis préfixes relocalisés, neuf archives réellement sélectionnées exactes. 63 fichiers/profil, manifestes H 8e4661b559405e80346b9dda5b7ccb71a30ff126063a3b430c18cc89078b7ef0, D 5caa0698a544e3ff65dd0ce381b361481aa53ab5264f766b67e63c5ee1709218, R adc0e285e9bb17c4fb5bb9340a1568dde9fc5e1d547677cbe3eec1a03526e2bd. Ancien autonome H 3/3 et D/R six OELF également repassés sans modification. Aucun test PS4 réel, aucun remplacement automatique de fournisseur.

Profil statique FreeType Kit 2.15.0 (version PC 26.7.20) et Expat Kit 2.11.0 exacts, manifestes verrouillés. Iconv activé ; Fontations/Rust, outils, NLS, docs, tests externes, construction de cache lors de l'installation désactivés. Le préprocesseur Orbis conserve ses contrôles de mode ; le générateur gperf sépare les données de grammaire des déclarations C injectées par le compilateur.

```bash
./toolchain/build-fontconfig.sh "$MODE" "$SDK" "$ARCHIVE" "$MESON_SCRIPT" "$FREETYPE_PREFIX" "$EXPAT_PREFIX" "$OUTPUT"
./toolchain/package-fontconfig.sh "$MODE" "$FREETYPE_PREFIX" "$EXPAT_PREFIX" "$OUTPUT"
./toolchain/test-fontconfig.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$FREETYPE_PREFIX" "$EXPAT_PREFIX" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$FREETYPE_PREFIX/lib/pkgconfig:$EXPAT_PREFIX/lib/pkgconfig"
pkg-config --static --cflags --libs fontconfig
```

```cmake
set(FONTCONFIG_FREETYPE_ROOT "/chemin/freetype")
set(FONTCONFIG_EXPAT_ROOT "/chemin/expat")
find_package(Fontconfig 2.18.2 EXACT CONFIG REQUIRED PATHS "${FONTCONFIG_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE Fontconfig::Fontconfig)
```

L'application fournit un fichier XML absolu `FONTCONFIG_FILE` ou utilise `FcConfigCreate` + `FcConfigParseAndLoadFromMemory` puis `FcConfigBuildFonts`. Les directories des polices et du cache writable sont explicitement renseignées dans le XML, sans reprise implicite de /etc, HOME, XDG ou répertoires système ; absence de configuration explicite = échec observable. Les modèles upstream restent à disposition de l'application ; aucun lien conf.d préactivé. Exemple pour un dossier de données applicatif (adapter aux montages disponibles) :

```xml
<fontconfig>
  <dir>/app0/fonts</dir>
  <cachedir>/data/application/fonts-cache</cachedir>
  <config><rescan><int>0</int></rescan></config>
</fontconfig>
```

Qualification hôte C/C++/CMake 3/3 : deux polices libres DejaVu Sans/Serif (paquet distribution, aucune police redistribuée), fichier et XML mémoire, sélection de famille et U+00E9, cache explicite relu, absence de fichier de config signalée. Compilations Debug/Release et six OELF, puis six OELF après relocalisation complète. Les appels lstat/readlink du SDK ne prouvent pas la disponibilité réelle des capacités filesystem ; ne pas assimiler cache, résolution des liens, mmap ou rendu console à une validation matérielle. Aucun test PS4 réel, préfixes optionnels distincts du SDK actif.

## 📄 libxslt statique 1.1.45 / EXSLT 0.8.25

Fournisseur XSLT générique facultatif sur libxml2 2.15.4 corrigé (catalogue explicite #390), zlib transitif exact. Depuis #408, le nouveau paquet exige l'identité version/archive/deux en-têtes zlib du libxml2 #406 à chaque build, packaging et test, puis lie son manifeste exact ; les anciens paquets restent attachés au libxml2 précédent. Source [GNOME officielle](https://download.gnome.org/sources/libxslt/1.1/libxslt-1.1.45.tar.xz), SHA-256 officiel verrouillé, signature non vérifiée. Licence MIT (Copyright copié), aucune redistribution binaire. XSLT et EXSLT statiques, threads/profiler activés ; programmes, Python, plugins dynamiques et crypto EXSLT/Gcrypt non qualifiés désactivés (le reste d'EXSLT est compilé). Ne pas confondre version de l'archive 1.1.45 et EXSLT/PC 0.8.25.

La politique embarquée exige une décision explicite de l'application pour toute I/O XSLT : lecture de styles chargés par chemin, document(), import/include et sorties secondaires ; droits absents/refus/erreurs de callback ne permettent pas l'I/O. Conserve les fonctions publiques de sécurité et leur contrat ; le chargeur XML standard applique NO_XXE et NONET aux documents qu'il parse, aucun repli catalogue implicite. Les transformations locales sur arbres mémoire restent utilisables sans politique de fichiers. Pour un style local explicitement autorisé, l'application choisit un callback précis avec `xsltSetSecurityPrefs` et le contexte approprié (politique globale uniquement pour lecture initiale du style, restaurer ensuite ; éviter les mutations concurrentes). Les sorties mémoire sont privilégiées ; la sérialisation directe par l'application et un chargeur personnalisé restent sous sa propre responsabilité, pas une sandbox système. Pas de test réseau, entrée adversariale ou écriture de fichier par l'API effectué.

```bash
# Cible : ZLIB_PREFIX=$SDK, MODE=debug/release.
# Hôte : MODE=host, ZLIB_PREFIX=préfixe hôte source exact.
zlib_args=()
if [ "$MODE" = host ]; then zlib_args+=("$ZLIB_PREFIX"); fi
./toolchain/build-libxslt.sh "$MODE" "$SDK" "$ARCHIVE" "$LIBXML2_PREFIX" "$OUTPUT" "${zlib_args[@]}"
./toolchain/package-libxslt.sh "$MODE" "$SDK" "$LIBXML2_PREFIX" "$OUTPUT" "$ZLIB_PREFIX"
./toolchain/test-libxslt.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$LIBXML2_PREFIX" "$CREATE_FSELF" "${zlib_args[@]}"
export LIBXSLT_LIBXML2_ROOT="$LIBXML2_PREFIX"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$LIBXML2_PREFIX/lib/pkgconfig:$ZLIB_PC_DIR"
pkg-config --static --cflags --libs libexslt
"$OUTPUT/prefix/bin/xslt-config" --cflags --libs
```

`xslt-config` statique et `xsltConf.sh` (à sourcer avec XSLT_PREFIX explicite) n'utilisent aucun préfixe de build ; les options de plugins/dynamique ne sont pas disponibles. En CMake fixer les racines exactes y compris zlib :

```cmake
set(LIBXSLT_LIBXML2_ROOT "/chemin/libxml2")
set(LIBXML2_ZLIB_LIBRARY "/chemin/libz.a")
set(LIBXML2_ZLIB_HEADER_DIR "/chemin/include")
find_package(LibXslt 1.1.45 EXACT CONFIG REQUIRED PATHS "${LIBXSLT_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE LibXslt::LibExslt)
# LibXslt::LibXslt disponible séparément.
```

Hôte C/C++/CMake 3/3 : deux transformations mémoire originales identiques, Unicode/tri/math:max, droit local absent refusé visiblement puis lecture style synthétique choisie via callback. H/D/R RC0 ; six OELF puis six après relocalisation complète, PC/CMake/outils vérifiés. Aucun chemin de préfixe temporaire dans les chaînes de libxslt runtime ni métadonnées PC/CMake/outils. Aucun test PS4 réel, préfixes versionnés distincts du SDK actif. Requalification #408 sur SDK 5b55519/zlib 1.4 et libxml2 #406 : H/D/R RC0, trois exécutions hôte identiques, six OELF D/R puis six depuis préfixes relocalisés. 104 fichiers par profil ; manifestes D c01e9e4dcdc6ce71b823fe9ac6342c0fe81f9d22e233deebc6c0ebfe23c53ebc et R 035bb1acf87b0c6d4712fac696ff26b349dc190015c9596281e256db704d7cb4. Pas de modification I/O ni de promotion automatique.
