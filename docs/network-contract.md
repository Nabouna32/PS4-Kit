# 🔬 Vérifier les contrats réseau hors console (#220)

> Version : 1.39 | Dernière mise à jour : 2027-01-02 13:39 (Europe/Paris)

## 📌 Résumé
Dans 0b58abe, Net fournit la couche réseau et NetCtl renseigne sur la connexion. Un lien actif ne garantit ni résolution DNS ni accès au service. Http et Ssl ont des en-têtes sans bibliothèques dédiées exportées. NetCtlV6 reste indisponible. Garder HTTP et TLS dans une pile portable avec validation du nom et de la chaîne.

## 📡 Résultat matériel : interfaces et SSDP

[La sonde 609](../samples/platform-check/README.md) confirme que NetCtl rapporte IPv4, masque et MAC valides alors que SIOCGIFCONF renvoie errno 25 et getifaddrs errno 43. Le bind UDP 1900 avec réutilisation et le port automatique réussissent ; 55353 échoue EACCES. Ceci ne qualifie ni annonces ni découverte SSDP complète. Le contrat générique ci-dessous fournit l'interface active autorisée sans inventer des informations sur les autres interfaces.

## 🔗 Snapshot IPv4 NetCtl (#611)

L’[interface générique](../runtime/ps4-kit/network_info.h) lit une configuration IPv4 active, non une liste exhaustive. L’appelant reste propriétaire de NetCtl. Adresse et masque contigu sont obligatoires, diffusion calculée uniquement pour les préfixes <31 ; adresse MAC facultative validée (jamais journalisée). Les retours natifs restent distincts de la validation, sortie intacte sur erreur obligatoire. Aucun flag multicast inventé. Tests hôte C/C++ ASan/UBSan et liens Orbis D/R avec SDK d0dc74a réussis ; le helper est présent dans l'export stable décrit dans le [guide SDK](sdk-llvm22.md#-promotion-vers-le-sdk-unique), contrôlé par le check complet. Le consommateur Kodi a adopté l’export 1813019 ([#944](https://github.com/Nabouna32/Kodi-PS4/pull/944)) et intégré l’adaptation SSDP ([#945](https://github.com/Nabouna32/Kodi-PS4/pull/945)). La découverte UPnP réelle n’est pas encore qualifiée. Dans le candidat privé 01.03 de [Kodi #951](https://github.com/Nabouna32/Kodi-PS4/pull/951), la MAC a été affichée en console ; aucun identifiant divulgué.

## 🧪 Hôte
`python3 -B toolchain/test-network-contract.py` utilise Python 3 et OpenSSL 3 (essai local 3.14 et 3.5.5). Écoutes limitées au loopback. Adresses numériques via getaddrinfo sans requête DNS. Connexion IPv6 puis fermeture, HTTP et TLS en IPv4. Certificats temporaires, refus du mauvais nom, de la confiance absente et de l’expiration. Le client annule une requête bloquée et borne les délais.

## ⏳ Limites
Arrêt puis remplacement du serveur simulent une destination perdue et une reconnexion. Un vrai changement d’interface demande de relire NetCtl, résoudre à nouveau et rouvrir les sockets. DNS externe, IPv6 Orbis, accès entrant LAN et droits système restent inconnus. Le port UDP relève de #166.


## 🔐 Confiance PKCS#11 statique (qualification expérimentale)

Le témoin [p11-kit](../toolchain/test-p11kit-static.sh) valide la composition locale de deux cibles facultatives p11-kit 0.26.6 et trust, sans modifier le SDK exporté. Il applique un [patch borné](../toolchain/p11-kit-0.26.6-static.patch) aux [sources amont 0.26.6](https://github.com/p11-glue/p11-kit/releases/tag/0.26.6). L’archive et la notice COPYING (BSD à 3 clauses ; conserver également les notices des fichiers amont) sont contrôlées par SHA-256. Aucune source tierce ni binaire n'est distribué par le Kit. La version d'essai de libtasn1 est 4.21.0.

La nouvelle option Meson `ps4kit_static_trust` est désactivée par défaut ; seuls les deux nouveaux targets utilisent le macro dédié. Le module nommé exactement `ps4kit:trust` passe par le gestionnaire amont, sa configuration de confiance et son cycle d’initialisation/finalisation géré. Les autres chemins conservent le comportement amont ; un identifiant statique inconnu ou une adresse de serveur sur le module statique est refusé. L’entrée trust est nommée distinctement de C_GetFunctionList ; seul le constructeur du proxy initialise l’état commun. Le lien du témoin conserve explicitement ce constructeur.

Préparer un export SDK vérifié, l’archive officielle p11-kit, deux préfixes distincts libtasn1 4.21.0 (hôte et Orbis, archive statique et pkg-config), Meson, Ninja, OpenSSL, patch, Clang/LLVM (version du verrou SDK), asn1Parser et create-fself hôtes dans PATH.

```bash
bash toolchain/test-p11kit-static.sh "$SDK" "$P11_ARCHIVE" "$HOST_TASN1" "$ORBIS_TASN1"
```

Le test hôte crée des certificats synthétiques et un répertoire de configuration isolé. Il vérifie une ancre présente, le certificat distinct absent, le refus des identifiants/configurations invalides et d’une politique non approuvée, ainsi que l’indépendance des deux handles gérés pendant deux cycles. Il construit les bibliothèques et consommateurs C/C++20 Debug et Release pour Orbis, vérifie les symboles et les quatre OELF, sans exécuter sur console. Les fichiers temporaires et certificats synthétiques ne sont pas redistribués.

> [!WARNING]
> Le témoin utilise les closures statiques amont avec libffi désactivée. Ni serveur/remoting, ni authentification de pairs Unix, ni intégration GnuTLS, ni validation d’une chaîne TLS réelle ne sont qualifiés. Aucun succès TLS n’est simulé. Le prochain lot doit qualifier libffi, le chargement effectif des ancres et les refus TLS sur les versions verrouillées. Voir [#328](https://github.com/Nabouna32/PS4-Kit/issues/328).


## 🧩 Appels ABI libffi 3.8.3 statiques (#350)

[libffi 3.8.3](https://github.com/libffi/libffi/releases/tag/v3.8.3) est la dernière version stable officielle vérifiée le 27 décembre 2026 ; elle contient les corrections amont de sécurité des closures et des retours de structures. L'[archive officielle](https://github.com/libffi/libffi/releases/download/v3.8.3/libffi-3.8.3.tar.gz) et la notice LICENSE (MIT) sont épinglées SHA-256 dans la [recette](../toolchain/build-libffi.sh). Aucune modification du SDK ni du système hôte.

L'autoconf amont peut détecter le symbole memfd_create de libc.a, alors que le sysroot Orbis n'expose ni la déclaration ni MFD_CLOEXEC. La recette vérifie cette absence et que mmap compile avant de fixer explicitement ac_cv_func_memfd_create=no. Si le contrat change, la recette échoue. Le [patch borné](../toolchain/libffi-3.8.3-orbis-call-only.patch) désactive réellement les closures et Go closures : déclarations, définitions C/assembleur, allocation, trampolines, tables d'unwind associées, API de taille closure et mappings exécutables sont absents de l'archive Orbis. Pas de stub ni de succès fictif. Le build hôte reste amont.

### 📦 Préfixe et consommation

Préparer Bash, autoconf/make, LLVM (version du verrou SDK), CMake/Ninja, pkg-config et create-fself. Construire un paquet par profil host/debug/release, dans une sortie neuve.

```bash
./toolchain/build-libffi.sh "$MODE" "$SDK" "$LIBFFI_ARCHIVE" "$OUTPUT"
./toolchain/test-libffi-package.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs libffi
```

Le préfixe fournit libffi.a, ffi.h et ffitarget.h, notice, patch Orbis, profils et capacités explicites, inventaire SHA-256, métadonnées relocalisables. Sélection explicite :

```cmake
find_package(libffi 3.8.3 EXACT CONFIG REQUIRED
             PATHS "${LIBFFI_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE libffi::libffi)
```

L'entrée historique test-libffi.sh SDK ARCHIVE construit et teste les trois profils dans un répertoire temporaire (create-fself dans PATH). Ne pas mélanger profils, hôte et cible.

**Sélection active (#854).** Le [verrou consommateur](../toolchain/libffi-active.lock.json)
atteste séparément les inventaires D/R historiques, source, patch et notice
ainsi que le SDK LLVM 23.1.8 courant. Le profil cible reste strictement
appel-only ; le résolveur refuse un en-tête exposant `FFI_CLOSURES`,
une autre capacité ou un inventaire divergent. Aucun profil hôte
de production ajouté ni déclaration de callbacks Orbis.

```bash
./ps4-kit info "$SDK" --provider libffi --cmake-args debug
./ps4-kit info "$SDK" --provider libffi --pkg-config-args debug
```

Le 31/12/2026, les six témoins C/C++/CMake D/R avec SDK courant et
archives existantes sont liés et inspectés (OELF) ; les contrôles
négatifs compilation/lien de closure et inventaire des symboles
réussissent. La promotion du préfixe stable ne remplace aucun
composant du SDK central. CPython `_ctypes` et Kodi ne sont pas modifiés.
Aucune exécution PS4.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte C/C++/CMake : appels mixtes entier/flottant avec retour structure, ABI invalide rejetée, callback réel hôte et témoin appel seul refusé (code 6). Orbis : six OELF C/C++/CMake Debug/Release, puis six depuis préfixes relocalisés, conformes ; vérification des symboles et refus explicites de la closure à la compilation et au lien. Aucune exécution PS4.

> [!WARNING]
> Le profil Orbis est strictement appel-only, pas de closure ou callback généré, ni permission W^X présumée. Ce contrat ne suffit pas à activer p11-kit Orbis avec libffi ou CPython _ctypes complet. Une intégration consommateur doit prouver ses propres fonctionnalités et refus ; conserver _ctypes désactivé si les closures sont exigées. Voir la [grille permanente](a-tester.md).

## 🔒 GnuTLS statique et consommation applicative (#332)

La [recette TLS autonome](../toolchain/build-tls-prefix.sh) compose GnuTLS **3.8.14** (branche stable 3.8.x, [publication et avis de sécurité amont](https://www2.gnutls.org/news.html), 18 novembre 2026) et p11-kit **0.26.6** avec GMP, Nettle/Hogweed, libtasn1, libunistring et libidn2. Le [verrou des archives](../toolchain/tls-sources.sha256) maintient leurs versions exactes, formats, URLs officielles et SHA-256 ; les six archives de dépendances ont été comparées octet pour octet à leurs téléchargements officiels, la signature GnuTLS a été vérifiée avec le trousseau officiel (empreinte primaire E987AB7F7E89667776D05B3BB0E9DD20B29F1432). C'est le couple qualifié ici, pas une affirmation de compatibilité Nettle 4.0. Aucun téléchargement ni modification du SDK n'est effectué par la recette.

### 📦 Construire et consommer un préfixe

- Requiert Bash, Meson, Ninja, LLVM (version du verrou SDK), Python, GNU make, pkg-config, m4 et outils de compilation hôte. Préparer les sept archives exactes dans un répertoire, sans les décompresser.
- Exécuter `toolchain/build-tls-prefix.sh MODE SDK ARCHIVES OUTPUT RUNTIME_PREFIX` avec chemins absolus, OUTPUT neuf. MODE = host, debug ou release ; pour host, RUNTIME_PREFIX = OUTPUT/prefix. Pour Orbis, RUNTIME_PREFIX est un chemin de données de l'application, par exemple /app0/ps4kit-tls. Le générateur ASN.1 est compilé et exécuté sur hôte, jamais sur Orbis. Le sous-script de composition GnuTLS reste interne à cette recette.
- Le résultat compilable est OUTPUT/prefix ; `OUTPUT/work` contient les sources et constructions, pas les bibliothèques nécessaires au consommateur. Conserver un préfixe distinct par profil et par révision du Kit ; après vérification du manifeste, déplacer le préfixe cible dans un emplacement permanent hors du répertoire d'une application. Les fichiers de travail peuvent être retirés après obtention des preuves ; le préfixe cible n'en dépend pas. L'export SDK partagé n'est pas modifié.
- Le consommateur inscrit **uniquement** PREFIX/lib/pkgconfig dans PKG_CONFIG_LIBDIR, vide PKG_CONFIG_PATH et utilise `pkg-config --static --cflags gnutls` et `pkg-config --static --libs gnutls` ; conserver les options whole-archive et entourer le lien statique par start-group/end-group. Les métadonnées sont relatives au préfixe ; le chemin de données PKCS#11 compilé reste absolu et distinct du préfixe de compilation.
- Installer au chemin de données choisi uniquement les fichiers de configuration sous etc/pkcs11 et share/p11-kit/modules et une ancre autorisée share/anchors/root.pem ; aucune racine n'est incluse. Le préfixe contient le verrou, les adaptations, le profil, le manifeste SHA-256 des fichiers et les notices de licence de chaque composant sous share/. Ne pas le redistribuer sans respecter les obligations de fourniture du code source correspondant, de notices et de reliaison (LGPL/GPL/BSD selon composants, notamment GnuTLS bibliothèque LGPL 2.1 ou ultérieure). Les sources ne sont pas redistribuées ici.
- Le [test du préfixe](../toolchain/test-tls-prefix.sh) prend MODE SDK PREFIX CREATE_FSELF ; utilise uniquement un paquet de qualification vide pour host. Les certificats synthétiques temporaires vérifient un vrai échange local chiffré, le mauvais nom, une racine étrangère et une politique de confiance désactivée. Le témoin exécute aussi la conversion IDNA2008 d’un nom Unicode et le refus UTF-8 invalide. Cible : copie du préfixe à un autre emplacement, consommation C/C++ en Debug/Release, contrôle OELF et du constructeur trust, pas d'exécution.

Le SDK expose `NL_LOCALE_NAME` et `nl_langinfo_l` (liaison C et C++ vérifiée sans exécution). Le [patch libunistring](../toolchain/libunistring-1.5-orbis-locale.patch) choisit ce contrat sur Orbis plutôt que `querylocale` non déclaré ; aucune locale n’est simulée.

Le préprocesseur Orbis injecte des déclarations avant le test de drapeaux de gnulib ; le [filtre borné des dépendances](../toolchain/filter-gnulib-warning-flags.py) est utilisé pour les trois configure libtasn1/libunistring/libidn2, et le [patch de configure](../toolchain/gnutls-3.8.14-warning-flags.patch) ne conserve que des options -W valides, sans désactiver le diagnostic SDK. Le [namespaceur](../toolchain/namespace-p11kit-static.py) préserve la carte publique amont et renomme les symboles externes privés, évitant les collisions réelles hex_encode, hex_decode et pkix_asn1_tab entre archives. Il vérifie la correspondance des définitions et refuse les collisions fortes. PKCS#11 local et IDNA2008 restent activés ; pas de serveur p11-kit, closures exécutables, DANE, TPM, ni compression optionnelle dans cette composition. La validation TLS et du nom n'est jamais désactivée. Aucun test PS4 réel : TCP, RNG, horloge, magasins de certificats et comportement TLS sur Orbis restent à qualifier.


### 📋 Preuves historiques du paquet TLS relocalisable (#337)

Fabrication da67dc9, SDK d'origine 0b3c6d4ef80700802b57553b7f7ca6a8281d581b,
manifeste 285403bcba4dcd1dc2afbc2748663709b03fa6b4608bb491d7d6741cfdbd0af4,
LLVM 22.1.2, GnuTLS 3.8.14, p11-kit 0.26.6 (trust local statique),
chemin runtime /app0/ps4kit-tls. Les quatre journaux historiques
attestent chacun deux OELF C/C++ (segments OK) et les symboles trust
statiques, avec six avertissements de compilation -pthread inutilisé.
Ils ne constituent pas une exécution réelle sur PS4.

| Vérification | SHA-256 OELF C | SHA-256 OELF C++ |
|---|---|---|
| Debug | ab1dbb71dfe207f4ca20013725380b0f5c2ada688dbd4abd2aca7840cf5a3b50 | 3600813be3e07834cf801cef91e3a9410377e772dd303c5a0f2b8a8d7df9cfbe |
| Debug relocalisé | 288533068e72781b613373e01f93b91ab9dda9c3b2d0dee64a65cb013580db59 | 067273b5eecff56dca1884e794db6da0f349799e1b400a58dc0e239f161d6bc0 |
| Release | b6e7373a2ae797c566301b551f51cdbbd7c45ed5b545b13999bbdbe3260948e5 | c26d4487fa57c5ee10901fd92cbecf633f98bf67c8ebb76f9e109d5346824944 |
| Release relocalisé | 4d30d70c4d6966c4d809e1c09ee4bfd0881aff8ffeaf15f0c8309e77a35d396d | e8a0e29a6657a5c82f231e56b158fe2845d79b31b281c7b2b79531883aac4f1a |

Les cinq notes d'origine (quatre journaux et provenance) ont été attestées
par SHA-256 lors de la [promotion #711](https://github.com/Nabouna32/PS4-Kit/pull/711).
La chaîne de compatibilité TLS/MHD ci-dessous s'appuie sur les manifestes
exacts d'origine, et la liaison du consommateur actuel est distincte.

## 🌐 Serveur HTTP/HTTPS embarqué libmicrohttpd (#339)

### 🔁 Compatibilité des paquets TLS/MHD immuables avec SDK zlib 1.4 (#430)

Les deux exports exacts b72030c et 5b55519 sont attestés par le [verrou de compatibilité](../toolchain/tls-mhd-sdk-compatibility.json), distinct des manifestes d'origine. Le diff comprend seulement zlib headers/archive/PC/licence, quatre archives Mesa, ajout fd.h et retrait du raccord optionnel historique. Le runtime et tous les autres fichiers sont identiques. GnuTLS est construit `--without-zlib`; aucune dépendance PC zlib/Mesa ni présence des headers zlib/zconf dans les tables DWARF des neuf archives. 234 symboles externes hors fermeture D/R, aucune intersection avec les définitions exportées de toutes les archives SDK modifiées (ancienne et nouvelle). Aucune raison de reconstruire ni de retaguer.

```bash
./toolchain/test-tls-mhd-sdk-compatibility.sh "$MODE" "$OLD_SDK" "$NEW_SDK" "$TLS_PREFIX" "$MHD_PREFIX" "$CREATE_FSELF"
# MODE=debug ou release ; chemin des paquets historiques exacts.
```

D/R RC0 : 12 OELF C/C++ (TLS relocalisé + MHD préfixe initial et relocalisé), trace de la fermeture des neuf archives exactes après déplacement, aucune sélection d'archive SDK modifiée. Les SHA des manifestes TLS/MHD restent strictement ceux du verrou ; preuve de requalification du nouveau SDK, pas une reconstruction ni une validation réelle. Essais hôtes antérieurs sur les mêmes bytes restent attribués à ces paquets, pas de nouveau test réseau. Les consommateurs doivent verrouiller le nouvel export et conserver les manifests de paquets existants exacts, puis revalider leur intégration. Contrat transport Orbis inchangé, aucun test PS4 réel.

Pour l’export additif c9cef58, la [qualification historique AVC](sdk-llvm22.md#-extension-des-reliaisons-historiques-545) relie de nouveau les mêmes fournisseurs TLS/MHD avec le delta SDK exact. Le verrou #430 garde son périmètre b72030c → 5b55519 ; ne pas le modifier ni assimiler la reliaison à un essai réseau.

La [recette libmicrohttpd](../toolchain/build-microhttpd.sh) fournit **GNU libmicrohttpd 1.0.11** statique avec GnuTLS 3.8.14 issu du préfixe TLS précédent, sans le reconstruire ni le dupliquer. L'[archive officielle](https://ftp.gnu.org/gnu/libmicrohttpd/libmicrohttpd-1.0.11.tar.gz) est verrouillée par SHA-256 dans la recette ; signature OpenPGP GNU vérifiée (empreinte D8423BCB326C7907033929C7939E6BE1E29FC3CC). Fonctionnalités : HTTP, HTTPS, Basic et Digest SHA-256, POSIX threads, poll et socketpair sur Orbis, sans epoll. Le lien statique avec HTTPS relève de la LGPL 2.1 ; conserver la notice, le code source correspondant et les obligations de reliaison avant une éventuelle redistribution.

### 📦 Préparer le paquet et le consommateur

- Préparer le SDK et le préfixe TLS du même profil, Clang/LLVM (version du verrou SDK), GCC hôte, GNU make, pkg-config et l'archive verrouillée. Aucun téléchargement ni écriture de l'export SDK dans la recette.
- La commande ci-dessous construit dans un répertoire neuf et produit `OUTPUT/prefix` avec archive, en-tête, notice, métadonnées pkg-config relatives et manifestes SHA-256 (profil, source et identité du préfixe TLS).
- Conserver les préfixes TLS et MHD séparément, chacun sous son chemin active/<profil> pérenne. Les versions et empreintes exactes restent dans les verrous ; vérifier les manifestes et la liaison du consommateur lors du remplacement.

```bash
bash toolchain/build-microhttpd.sh "$MODE" "$SDK" "$MHD_ARCHIVE" "$TLS_PREFIX" "$OUTPUT"
bash toolchain/test-microhttpd.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$TLS_PREFIX" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$TLS_PREFIX/lib/pkgconfig"
pkg-config --static --cflags libmicrohttpd
pkg-config --static --libs libmicrohttpd
```

Conserver les archives de la fermeture statique (GnuTLS et ses dépendances privées), les options whole-archive/no-whole-archive de p11-kit et l'encadrement start-group/end-group. Ne pas substituer une bibliothèque hôte ni un autre profil. TLS ne doit jamais provoquer un repli HTTP silencieux : si HTTPS est demandé, une identité serveur absente ou invalide doit empêcher le démarrage.

### 🧪 Qualification

Sur WSL (27 décembre 2026), le script final du commit `206ebe397b49195e1cc159fb404c7ef705e96d88` a compilé et exécuté le témoin hôte avec préfixes MHD et GnuTLS construits localement. HTTP et HTTPS sur boucle locale : réponses 200/401/404, authentification Basic et Digest SHA-256 positive et négative, certificat serveur invalide refusé au démarrage, CA étrangère et mauvais nom refusés (curl 60), arrêt de l'écoute (curl 7) et redémarrage. Certificats et identifiants synthétiques temporaires seulement. Les quatre liens C/C++ Orbis Debug/Release passent `check-oelf` avec symboles MHD, gnutls_handshake et constructeur statique trust. L'exécution sur PS4, le packaging d'une application et l'accessibilité hors boucle locale demeurent non vérifiés ; aucun service activé par le Kit. Voir la [grille permanente](a-tester.md).

## 🔐 OpenSSL statique LTS (#342)

La [recette OpenSSL](../toolchain/build-openssl.sh) fournit **OpenSSL 3.5.10 LTS** (correctifs de sécurité publiés le 1er décembre 2026), libssl/libcrypto statiques avec zlib, pour les applications et runtimes qui nécessitent cette API. Le [tarball officiel signé](https://github.com/openssl/openssl/releases/tag/openssl-3.5.10) et la notice Apache-2.0 sont verrouillés par SHA-256 ; signature vérifiée (clé primaire B146647E45A7B33947AB226B2A2C87D161692D40). Le fournisseur GnuTLS précédent demeure indépendant, pas de remplacement implicite.

La recette cible BSD-x86_64 et garde les optimisations assembleur amont. L'[adaptation Orbis](../toolchain/openssl-3.5.10-orbis-strerror.patch) utilise le retour POSIX int de strerror_r même avec _GNU_SOURCE ; le script exige ce contrat de type avant application. Le moteur devcrypto est exclu car crypto/cryptodev.h n'est pas exposé par le SDK. L'async par changements de contexte reste désactivé : la liaison getcontext seule est possible mais ne prouve pas l'exécution des fibres. Pas de modules dynamiques, DSO ni CLI OpenSSL intégrée. Le fournisseur default intégré est qualifié ; présence statique des initialiseurs base/legacy, sans activation automatique de legacy. Aucune certification FIPS revendiquée.

### 📦 Construire et consommer

Préparer Bash, Perl, make, LLVM (version du verrou SDK), pkg-config, patch, l'archive verrouillée et le SDK (zlib déjà fourni). Depuis #402 le mode hôte exige le [préfixe zlib de qualification](../toolchain/build-host-zlib.sh) reconstruit depuis le verrou source 1.4, jamais le zlib hôte implicite. Le mode cible utilise uniquement le SDK vérifié ; [check-zlib-provider](../toolchain/check-zlib-provider.sh) identifie la version et les hashes archive/zlib.h/zconf.h. Les paquets précédents restent immuables et ne sont pas retaggés. Le préfixe de données de l'application (`RUNTIME_PREFIX`, par exemple `/app0/ps4kit-openssl`) reste distinct du préfixe de compilation.

```bash
# Hôte : préparer zlib exactement depuis le verrou source, dans une sortie neuve.
./toolchain/build-host-zlib.sh "$ZLIB_ARCHIVE" "$HOST_ZLIB_BUILD"
# Cible : MODE=debug/release, ZLIB_PREFIX=$SDK, sans dernier argument.
# Hôte : MODE=host, ZLIB_PREFIX=$HOST_ZLIB_BUILD/prefix, ajouter ce dernier argument.
zlib_args=()
if [ "$MODE" = host ]; then zlib_args+=("$ZLIB_PREFIX"); fi
./toolchain/build-openssl.sh "$MODE" "$SDK" "$OPENSSL_ARCHIVE" "$OUTPUT" "$RUNTIME_PREFIX" "${zlib_args[@]}"
./toolchain/test-openssl.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" "${zlib_args[@]}"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$ZLIB_PREFIX/lib/pkgconfig"
pkg-config --static --cflags openssl
pkg-config --static --libs openssl
```

Le paquet autonome contient les deux archives, les en-têtes, notice, métadonnées pkg-config et CMake relatives, identité du profil et préfixe de données, source, patch et inventaire SHA-256. Le paquet enregistre `share/openssl-zlib.identity` (version, archive et deux en-têtes) ; pkg-config déclare `Requires.private: zlib = ...` et CMake vérifie réellement les hashes de la cible statique ZLIB::ZLIB. La fermeture statique Orbis déclare explicitement zlib, `-pthread -lSceNet` : getaddrinfo issu de la libc appelle sceNetGetDnsInfo, résolu par le SDK. Le fournisseur hôte conserve `-ldl -pthread`, sans SceNet. Pour la résolution CMake hôte, fixer `ZLIB_ROOT` au préfixe hôte qualifié. Les chemins de configuration, certificats, engines et modules sont dérivés du préfixe runtime explicite, non du dossier build : staging via DESTDIR, aucune écriture à ce chemin réel. Engines/modules restent désactivés ; les valeurs API ne sont pas des capacités dynamiques. Ne pas substituer de bibliothèque hôte ni ignorer les dépendances privées.

```cmake
set(OPENSSL_USE_STATIC_LIBS TRUE)
find_package(OpenSSL 3.5.10 EXACT CONFIG REQUIRED
             PATHS "${OPENSSL_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE OpenSSL::SSL)
```

Conserver un paquet par profil, versionné et vérifié avant et après copie ; ne pas modifier le SDK actif. Le paquet n'inclut ni ancre de confiance réelle, ni identité serveur. Le témoin initialise avec `OPENSSL_INIT_NO_LOAD_CONFIG`, vérifie magasin de confiance vide avant ancre synthétique, et les chemins virtuels attendus. Une application doit configurer explicitement la confiance et vérifier nom/certificat ; jamais de repli TLS silencieux. Respecter les notices OpenSSL et zlib/SDK pour la composition effectivement redistribuée.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte et Orbis Debug/Release construits avec recette verrouillée, SDK b72030c (LLVM 22.1.2). Trois exécutions hôte (C/C++ et CMake) ont contrôlé SHA-256, AES-GCM et refus de tag invalide, zlib, démarrage avec certificat serveur valide et rejet du certificat invalide, échanges TLS 1.2+ sur loopback, mauvais CA (code X509 20), mauvais nom (62), arrêt TCP et nouveau cycle valide. Les six OELF C/C++/CMake Debug/Release sont conformes, y compris depuis les préfixes relocalisés. La trace du lieur vérifie libcrypto/libssl du paquet et libz.a du SDK, les symboles deflate/inflate et l'import libSceNet.so. Aucun test PS4 réel : RNG, connexion et threads Orbis, horloge/certificats et changement de réseau à qualifier dans la [grille permanente](a-tester.md).

Requalification #402 avec SDK 5b55519 (zlib 1.4) et zlib hôte source 1.4 : C/C++/CMake 3/3, chemins runtime et magasin initial vide vérifiés, TLS loopback synthétique et compression, six OELF D/R puis six depuis préfixes relocalisés. Refus de la fermeture cible 1.3 avant liaison (identité différente, CMake EXACT), aucune substitution. Le paquet #402 contient 155 fichiers par profil ; manifestes D bc737a9b85d622e96ac323648ceb0b41725f7492b925fa048e6be9785d4179e8 et R 72389560b88e62aab99a2ba2ecdb337a57c01dad241d4d11c9cb8e5d84251ee5. Les anciennes preuves ci-dessus restent historiques, les paquets consommateurs doivent être requalifiés. Audit GnuTLS/TLS/MHD D/R : manifests intègres, fermeture PC sans zlib et aucune référence à ses symboles dans les archives ; GnuTLS construit sans zlib. Pas de reconstruction de ces fournisseurs indépendants pour ce changement.


## 🌐 libsmb2 statique 7.0.0 (#301)

La [recette SMB2/3](../toolchain/build-libsmb2.sh) fournit libsmb2 7.0.0 (19 novembre 2026), avec énumération srvsvc autonome niveaux 0/1/2, sans libdcerpc. [Tag officiel](https://github.com/sahlberg/libsmb2/releases/tag/libsmb2-7.0.0) annoté bfda90bfb7634b99bcbc978855e91a9a551edf82 vers commit 62a861a043fadb69ee375464efb17e94099f8f76, archive officielle codeload par commit vérifiée par SHA-256. Tag et commit non signés, pas de signature revendiquée. Le macro LIBSMB2_SRVSVC_V2 identifie l'API d'énumération 7.x, incompatible avec des consommateurs de l'ancienne API. QUIC, RDMA, Kerberos/GSSAPI, outils et libdcerpc ne sont pas inclus ; leur activation demande une qualification séparée.

### 🔒 Sécurité et transport

Le [patch](../toolchain/libsmb2-7.0.0-security.patch) impose OpenSSL 3.5.10/RAND_bytes (aucun repli random), efface le tampon en cas d'échec et refuse l'initialisation, le challenge NTLMSSP ou le nonce de scellement. Le PDU dont la signature ou le scellement échoue n'est pas envoyé. Le contrôle FD opt-in du [Kit](sdk-llvm22.md) exige non-héritage et non-blocage relus : échec explicite, pas de traduction d'option socket non qualifiée. Les conversions endian Orbis utilisent les fonctions inline du SDK. Un consommateur qui exige signature et chiffrement doit les demander explicitement ; le témoin utilise SMB 3.1.1 + NTLMSSP, signature requise et scellement obligatoire dans le mode chiffré. Aucun SMB1, aucune désactivation de sécurité pour rendre une connexion possible. Le chemin transport sur Orbis reste non vérifié (#357) : les liens OELF ne prouvent pas qu'un descripteur puisse accepter les drapeaux nécessaires.

### 📦 Préfixe et consommation

Préparer Bash, patch, tar, CMake, Ninja, LLVM (version du verrou SDK), pkg-config et l'archive verrouillée. Préparer le fournisseur OpenSSL exact du même profil et le SDK. Depuis #404, l'identité zlib transitive #402 doit aussi correspondre ; hôte : préfixe zlib 1.4 source qualifié, cible : SDK vérifié. Sortie neuve, séparée du SDK actif :

```bash
# Cibles : ZLIB_PREFIX=$SDK, MODE=debug/release.
./toolchain/build-libsmb2.sh "$MODE" "$SDK" "$SMB_ARCHIVE" "$OPENSSL_PREFIX" "$OUTPUT"
./toolchain/test-libsmb2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$OPENSSL_PREFIX" "$CREATE_FSELF"
# Hôte : ZLIB_PREFIX=préfixe hôte qualifié, MODE=host.
./toolchain/build-libsmb2.sh host "$SDK" "$SMB_ARCHIVE" "$OPENSSL_PREFIX" "$OUTPUT" "$ZLIB_PREFIX"
./toolchain/test-libsmb2.sh host "$SDK" "$OUTPUT/prefix" "$OPENSSL_PREFIX" "$CREATE_FSELF" "$SMB_ARCHIVE" "$ZLIB_PREFIX"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$OPENSSL_PREFIX/lib/pkgconfig:$ZLIB_PREFIX/lib/pkgconfig"
pkg-config --static --cflags --libs libsmb2
```

En CMake, définir SMB2_OPENSSL_PREFIX à la racine exacte du paquet OpenSSL. Le fournisseur refuse un manifeste/profil différent et la substitution hôte ; OpenSSL vérifie la fermeture statique zlib exacte. Sur hôte, fixer ZLIB_ROOT au préfixe hôte qualifié.

```cmake
find_package(libsmb2 7.0.0 EXACT CONFIG REQUIRED
             PATHS "${SMB2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE SMB2::SMB2)
```

Le préfixe fournit libsmb2.a, en-têtes (dont libsmb2-share-enum.h), notices, profil, source, patch, en-tête FD, manifeste SHA-256 et métadonnées relatives. Fermeture statique : libcrypto exact, zlib, Threads, import SceNet sur Orbis seulement. Conserver les préfixes versionnés distincts, vérifier leurs manifestes et relancer les sondes après relocalisation. Bibliothèque LGPL-2.1-or-later et modifications sous les mêmes conditions ; préserver notices, code source correspondant, modifications et possibilité de relier le consommateur avec une bibliothèque modifiée avant toute redistribution statique. Le dépôt ne contient pas les binaires. libdcerpc sous BSD-2 séparée, non construit. Ni NFS ni option combinée PS4_KIT_NETFS ne sont déclarés qualifiés par ce seul fournisseur.

### 🧪 Qualification

Sur WSL le 27 décembre 2026 : constructions host/Debug/Release avec SDK b72030c (LLVM 22.1.2) et OpenSSL 3.5.10 exact ; exécutions C/C++/CMake du témoin hors connexion (version, URL, refus niveau srvsvc invalide et hors connexion). [Injection](../toolchain/test-libsmb2-security.c) de défaillance RAND_bytes : trois étapes d'initialisation, tampon effacé, nonce libéré et challenge non publié ; échec de signature provoque callback SHUTDOWN sans mise en file. [Fixture réseau](../toolchain/test-libsmb2-loopback.c) sur 127.0.0.1/port éphémère, restrictions bind/connect au lien, vérification getsockname, processus enfant arrêté et réattendu. SMB 3.1.1 réel, identifiants synthétiques : echo signé, echo signé et chiffré/déchiffré, mauvais mot de passe refusé (STATUS_LOGON_FAILURE), IPC$ DCE/RPC srvsvc niveaux 0/1/2 (noms et champs vérifiés), fichier synthétique lu, seek, EOF et position négative refusée. Le serveur ne lit aucun système de fichiers utilisateur. Six OELF C/C++/CMake Debug/Release conformes puis six depuis préfixes relocalisés : traces exactes des archives libsmb2/libcrypto. Aucune connexion externe, aucun test PS4 réel, pas de preuve d'interopérabilité Samba/Windows. Voir [grille permanente](a-tester.md).

Requalification #404 : SDK 5b55519/zlib 1.4 et OpenSSL #402 exacts. Hôte C/C++/CMake 3/3, tests de défaut RNG et signature existants, SMB 3.1.1 loopback signature/scellement, énumération 0/1/2, lecture/seek/EOF et refus contrôlés inchangés. Six OELF D/R puis six depuis préfixes relocalisés : trois archives exactes (libsmb2/libcrypto/libz). Manifestes des 19 fichiers D d4eb814501aff2a0d38eb6103ef6670e6481a70de300220eeee4f7d8245a9a4b et R 6aaba61355725dba73a335ce15fe53f05958a6f443d21e42ccce41bce9f2122b. L'ancien paquet reste lié à son OpenSSL exact ; aucune promotion matérielle, #357 reste.


## 🌐 nghttp2 statique 1.72.0 (#363)

La [recette nghttp2](../toolchain/build-nghttp2.sh) fournit la bibliothèque HTTP/2 seule (client/serveur en mémoire, HPACK et trames), version [1.72.0](https://github.com/nghttp2/nghttp2/releases/tag/v1.72.0) publiée le 21 décembre 2026. Archive officielle SHA-256 concordante avec le digest de l'asset, signature détachée vérifiée (clé 516B622918D15C478AB1EA3A5339A2BE82E07DEC, empreinte primaire F4F3B91474D1EB29889BD0EF7E8403D5D673C366, confiance locale non certifiée). Notice MIT conservée. Pas d'applications nghttp/nghttpd/nghttpx, de serveur démarré, d'HTTP/3 ou de dépendance TLS dans ce fournisseur. L'application consommatrice garde la charge du transport et de la validation de ses certificats.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM (version du verrou SDK), pkg-config et l'archive verrouillée. Construire chaque profil dans un répertoire neuf et séparer les préfixes versionnés du SDK actif.

```bash
./toolchain/build-nghttp2.sh "$MODE" "$SDK" "$NGHTTP2_ARCHIVE" "$OUTPUT"
./toolchain/test-nghttp2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig"
pkg-config --static --cflags --libs libnghttp2
```

```cmake
find_package(nghttp2 1.72.0 EXACT CONFIG REQUIRED
             PATHS "${NGHTTP2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE nghttp2::nghttp2_static)
```

Le préfixe fournit libnghttp2.a, en-têtes/version, configuration CMake profilée, pkg-config relatif, notice, verrou source, profil et manifeste SHA-256. Ne pas substituer une bibliothèque hôte ni mélanger profils. Le contrat CMake propage NGHTTP2_STATICLIB. Aucun service ni droit réseau n'est requis pour les tests ordinaires du fournisseur.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, hôte/Debug/Release construits avec SDK b72030c (LLVM 22.1.2). Trois exécutions hôte C/C++/CMake du [témoin](../toolchain/test-nghttp2.c) : versions exactes, deux streams HTTP/2 concurrents en mémoire avec SETTINGS, deux requêtes GET et réponses 200, en-têtes, DATA exactes, segmentation en petits blocs, fermeture streams et GOAWAY ; valeurs de retour contrôlées. Six OELF C/C++/CMake Debug/Release, puis six depuis préfixes relocalisés : conformes et trace de liaison libnghttp2 exacte. Aucun socket, aucun message malformé, aucun test PS4 réel. Horloge/transport cible reste à qualifier ; intégration libcurl hôte qualifiée (#361). Voir [grille permanente](a-tester.md).


## 🌐 libcurl statique 8.24.0 (#361)

La [recette libcurl](../toolchain/build-libcurl.sh) fournit une bibliothèque réseau moderne [8.24.0](https://curl.se/download.html) (9 décembre 2026), archive et notice curl épinglées SHA-256, signature vérifiée (empreinte 27EDEAF22F3ABCEB50DB9A125CC908FDB71E12C2). **SMB/SMBS retirés à 8.23.0, NTLM retiré à 8.24.0** : ces protocoles/capacités ne sont plus présents dans le code amont. Ne pas restaurer des protocoles retirés par rustine ni remplacer une composition utilisant ces fonctionnalités avant migration (libsmb2 autonome pour SMB ; authentification HTTP NTLM à résoudre séparément). Le fournisseur moderne est distinct, pas un remplacement implicite du curl 8.20 existant.

### 🔒 Composition du candidat

OpenSSL 3.5.10, zlib SDK 1.4 et hôte source 1.4 pour le paquet #412 (anciens paquets : SDK 1.3/hôte 1.3.1), Zstandard 1.6.0, Brotli decoder/common 1.2.1, nghttp2 1.72.0 et libidn2 2.3.8/libunistring 1.5 du préfixe TLS. Pas de GnuTLS comme backend concurrent, ni libpsl, libssh2, Kerberos/GSSAPI, LDAP, c-ares ou HTTP/3 non qualifiés. Les options privées sont déclarées, les versions et profils refusés s'ils diffèrent. DNS threadé et IPv6 compilés, HTTP/HTTPS, FTP/FTPS et autres protocoles affichés par les métadonnées réelles ; leur comportement cible reste à tester. Un consommateur doit configurer une ancre de confiance autorisée explicite (pas de CA intégrée, aucun repli sur la validation désactivée).

Le [patch FD](../toolchain/curl-8.24.0-fd.patch) applique la relecture du non-blocage/non-héritage au lieu de présumer le succès de la libc, y compris les sockets acceptés et les pipes de réveil ; pipe2 atomique hôte conservé si disponible, eventfd non qualifié cible exclu, pipe cible vérifié. Le SDK expose un header STREAMS stropts.h dont ioctl est incompatible avec sys/ioctl.h ; il est explicitement exclu sur Orbis. Pas de constante SO_NONBLOCK native inventée, aucune promesse de transport réel (#357). Le caractère fail-closed peut refuser l'ouverture plutôt que laisser un socket bloquant continuer.

### 📦 Préparer le candidat

```bash
# Cible : MODE=debug/release, ZLIB_PREFIX=$SDK.
# Hôte : MODE=host, ZLIB_PREFIX=préfixe hôte source exact.
zlib_args=()
if [ "$MODE" = host ]; then zlib_args+=("$ZLIB_PREFIX"); fi
./toolchain/build-libcurl.sh "$MODE" "$SDK" "$CURL_ARCHIVE" "$OPENSSL_PREFIX" "$ZSTD_PREFIX" "$BROTLI_PREFIX" "$NGHTTP2_PREFIX" "$IDNA_PREFIX" "$OUTPUT" "${zlib_args[@]}"
./toolchain/test-libcurl.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$OPENSSL_PREFIX" "$ZSTD_PREFIX" "$BROTLI_PREFIX" "$NGHTTP2_PREFIX" "$IDNA_PREFIX" "$CREATE_FSELF" "${zlib_args[@]}"
```

Conserver chaque préfixe distinct ; les profils et SHA des manifestes sont vérifiés par la recette et le témoin. En CMake, définir CURL_OPENSSL_PREFIX, CURL_ZSTD_PREFIX, CURL_BROTLI_PREFIX, CURL_NGHTTP2_PREFIX, CURL_IDNA_PREFIX, CURL_ZLIB_LIBRARY et CURL_ZLIB_INCLUDE aux valeurs exactes. Le paquet refuse un manifeste/profil ou identité zlib différente. `curl-zlib.identity` fixe version, archive et deux headers ; doit être identique à l'identité OpenSSL #402, et PC/CMake/curl-config la contrôlent. Aucun choix implicite de zlib hôte.

```cmake
find_package(CURL 8.24.0 EXACT CONFIG REQUIRED PATHS "${CURL_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE CURL::libcurl_static)
```

Pour pkg-config, utiliser PKG_CONFIG_LIBDIR contenant explicitement PREFIX/lib/pkgconfig et les répertoires des fournisseurs exacts, sans PKG_CONFIG_PATH. Lien statique, trace réelle ; sur hôte, sélectionner l'archive zlib identifiée au lieu de la .so de distribution (le script de test le fait). Le Kit conserve archive/en-têtes, notice et patch, métadonnées relatives, source, profils, manifestes des dépendances/zlib et inventaire. Respecter les licences de tous les fournisseurs effectivement redistribués.

### 🧪 Qualification partielle, lot non promu

WSL le 27 décembre 2026 : constructions host/Debug/Release rc0 après correction de détection des fournisseurs, stropts et suffixe Debug amont. Hôte C/C++/CMake du [témoin ordinaire](../toolchain/test-libcurl.c) : versions effectives exactes, fonctionnalités HTTP/2/Brotli/Zstd/IDN/IPv6/TLS/zlib, SMB absent, IDNA en locale C.UTF-8, création easy/multi et réveil sans connexion. Fermeture statique vérifiée (archives exactes), six OELF D/R puis six depuis préfixes relocalisés : conformes. Aucun test PS4 réel.

Les [témoins HTTP/1.1](../toolchain/test-libcurl-http.c) et [HTTP/2 indépendants](../toolchain/test-libcurl-h2.c) hôtes sont confinés à 127.0.0.1 et ports éphémères par wrappers bind/connect. Quatre requêtes HTTP/1.1 200 : contenu exact après décompression br/zstd/gzip et Basic synthétique. HTTP/2 h2c et TLS 1.3 avec ALPN h2 : réponse 200/Brotli, 46 octets UTF-8 synthétiques exacts ; CA synthétique et SAN IP vérifiés (verify 0). Le nouveau témoin H2 regroupe les dernières trames HEADERS/DATA/GOAWAY, puis échange close_notify sur TLS et TCP FIN/drainage (2 lectures observées), client et serveur RC0. Le premier témoin inachevé échouait par fermeture prématurée ; cette preuve distincte montre réponse et fermeture complètes, sans désactiver aucune vérification. Pas de connexion externe, identifiants ou certificat réel, aucune injection de messages invalides ; certificats/clé de fixture temporaires. Délais bornés et connexions séparées observés, pas de test d'interruption réseau réelle ni expiration de délai forcée.

`curl-config` relocalisé conserve versions, protocoles/features effectifs et renvoie la fermeture statique via PKG_CONFIG_LIBDIR explicite ; profils et manifestes des dépendances, archives libcurl et zlib exactes. Les préfixes PC/CMake et l'outil ont été retestés après relocation. Aucun changement de SDK actif ; conserver les consommateurs historiques utilisant SMB/NTLM jusqu'à résolution compatible et qualification d'intégration. Sur PS4, FD, réseau et tous les comportements matériels restent ⚪ non validés (#357 et [grille permanente](a-tester.md)).

Requalification #412 sur SDK 5b55519/zlib 1.4 et OpenSSL #402 exacts : H/D/R RC0, trois exécutions H C/C++/CMake, HTTP1 200 br/zstd/gzip/Basic quatre connexions locales, h2c + TLS1.3/ALPN H2 HTTP200/Brotli 46 octets exacts et GOAWAY/FIN/drainage complet, TLS vérif0. Six OELF D/R puis six depuis préfixes relocalisés et PC/CMake/curl-config exacts, 24 fichiers D/R ; manifestes D 724264ad42b7a9499f1780a15dbd0bd74d7da3c5e8149ab3d88b31dd64d999a8 et R 5ca4bc406bbfe77997e13bfcbe89a8a957b6e4c398d2661c616c37aa5b672989. Les protocoles retirés restent absents ; aucune promotion de curl historique, aucune PS4 réelle.

## 🌐 cURL 8.22.0 compatible SMB/NTLM — candidat #597

La préparation d’un nouveau candidat standard 8.22 se fait aussi avec `ps4-kit port libcurl-8-22 --ensure --sdk <SDK standard qualifié> --archive <archive> --output <famille>/candidate --fself <outil de test cible>`. La commande choisit les cinq fournisseurs actifs par profil, vérifie leurs inventaires, enchaîne les recettes de construction et de test en Debug/Release, et reconstruit uniquement si les entrées diffèrent. Aucune promotion ou modification du runtime. Le préfixe stable nghttp2 est désormais disponible : 26 fichiers Debug/Release de la génération 8f3b09c restent identiques aux manifestes de référence, vérifiés après promotion. L’ancien chemin est préservé provisoirement par des liens physiques aux mêmes données, pour les références historiques de Kodi ; aucun second contenu binaire stocké. Le paquet hôte n’est pas présent. Commandes et refus testés sur hôte, aucun nouveau cURL cible construit.

La version 8.24.0 reste le fournisseur moderne par défaut. Le dernier
tarball officiel conservant SMB/SMBS et NTLM ([table des versions](https://curl.se/docs/releases.html))
est 8.22.0. Kodi #828 utilise encore 8.20.0. La recette commune sélectionne
explicitement le candidat par `PS4_KIT_CURL_VERSION=8.22.0`, sans modifier
ni remplacer le SDK ou le fournisseur 8.24.0. Archive officielle xz
SHA256 `f7ef3ae8a22e521f289803fe93543eb64c329b58aa73a9e224dfd915a2a5f4f7`,
signature GPG vérifiée (empreinte publiée 27EDEAF22F3ABCEB50DB9A125CC908FDB71E12C2),
notice SHA256 `82f2f4427d6545ee5aaac4f0b80428da6cc8ba41c2cf5da3a03680ec327b9681`.
Cette série n'est pas recommandée comme version sûre : [38 avis amont](https://curl.se/docs/vuln-8.22.0.html),
contre 62 pour 8.20.0. La LTS commerciale n'a pas été acquise. Le [suivi des 38 avis et commits officiels](../toolchain/curl-8.22.0-security.json) distingue 18 hors profil réel (backends/protocoles/CLI absents), 20 rétroportages compilés (dont le changement de propriété du contexte fournisseur et le correctif CA adapté à ce changement), sans prétendre à une validation comportementale exhaustive ; les exclusions ne s'étendent pas à d'autres profils.

- Le profil Orbis de compatibilité utilise le [contrat socket](../runtime/ps4-kit/socket.h)
  pour SO_NONBLOCK explicite. Seul EINVAL du contrôle CLOEXEC sur un
  socket INET/INET6 neuf créé par cURL peut être accepté avec diagnostic
  et sans revendiquer CLOEXEC ; un callback utilisateur, un socket accepté,
  un autre défaut reste strict. Les pipes utilisent fcntl,
  pas une option de socket. La preuve réelle #599 a motivé une exception limitée
  aux deux descripteurs du pipe interne non bloquant de réveil : voir ci-dessous. Le [témoin hôte](../toolchain/test-curl-orbis-fd-compat.py)
  extrait les blocs réels et injecte le résultat des primitives : 8 cas UBSan
  réussis ; aucun socket réseau ou matériel testé.
- **Correction du réveil cURL (#599, 29/12).** Sur PS4 les sondes 01.01 et 01.02 (`1c899caf9589ad32` puis `bbe76b30da68c3de`) ont démontré que GETFD/SETFD renvoient EINVAL tant via libc que via sceKernelFcntl (`0x80020016`) pour pipe, fichier et socket ; F_GETFL/SETFL fonctionnent pour le pipe et `curl_multi_init` échoue errno 22. [Journal cible attribué](https://github.com/Nabouna32/PS4-Kit/issues/599#issuecomment-8200417186). Le [patch de réveil](../toolchain/curl-8.22.0-wakeup-pipe.patch) conserve la fonction amont multi/wakeup et admet uniquement EINVAL CLOEXEC sur les deux FD neufs du réveil interne non bloquant dans le profil Orbis de compatibilité déjà choisi. Relecture non-blocage obligatoire, autres erreurs et mode bloquant refusés, nettoyage des deux FD, diagnostic unique visible. **Aucune garantie CLOEXEC, profil destiné à l'application sans création de processus fils ; pas d'usage avec fork/exec ni exemption générale de FD.** Test hôte des blocs exacts sur pipes réels (écriture/lecture non bloquantes, erreurs et nettoyage) et sockets injectés PASS ; construction incrémentale H/D/R (un objet + relink), HTTP1, h2c et TLS hôte, C/C++/CMake 6 OELF D/R PASS. Manifestes candidats H `f11ebeae3dfa4c557f6e9f1291e85686077951dcaf20254320c75f4f7263771c`, D `51742435479c57bb945b5a12da13e87eb7029931b3824bb28849d7c39df41113`, R `138d77e1c0028a19c4d2e971aa1ce5708771eb8cf86a90398fbd81f8248cfabb`. Test réel du correctif et liaison du consommateur restant ; ne pas annoncer un réseau réparé avant le retest.
- [Série des 20 correctifs](../toolchain/curl-8.22.0-security.series) : les
  18 autres avis concernent des backends/protocoles/CLI absents du profil
  Orbis verrouillé. Les rétroportages partent des commits de correction
  officiels ; six nécessitent une adaptation par comparaison à trois voies
  des blobs vérifiés, notamment propriété du contexte OpenSSL par connexion,
  cache TLS par schéma, réentrance des sorties et pinning issu de la
  configuration de connexion. Le correctif de cache CA utilise à nouveau
  le contexte du fournisseur porté par la connexion. Les avertissements
  de compilation amont `__FreeBSD_version` non défini restent visibles.
  L'inventaire des avis ne garantit pas l'absence de vulnérabilité future
  ou la correction comportementale exhaustive : les essais réseau hôtes
  ordinaires ne remplacent pas la validation spécifique de chaque avis.
- WSL LLVM 23.1.8, SDK d0dc74a, OpenSSL 3.5.10, zlib 1.4, Brotli 1.2.1,
  Zstd 1.6.0, nghttp2 1.72.0 et IDN2 2.3.8. Builds D/R puis mise
  à jour in situ de 32 sources/en-têtes, 109 étapes Ninja par mode
  (invalidation des en-têtes internes, pas de nouveau SDK ni de compilation
  des dépendances cible). Six OELF C/C++/CMake et fermeture statique exacte
  réussis après les 20 rétroportages ; HTTP/HTTPS, FTP/FTPS, SMB/SMBS,
  NTLM, IDN, HTTP/2 et compression dans les métadonnées effectives.
  46 artefacts attestés par mode, manifestes D
  `c5e2cea5d86661549e0d1e72b5f9777c5d25f9df3f509294854113505db77356`,
  R `ab66f747b1e37344c12d8bed20e4955e5bb227ca34f58c84ac6188de32c104a0`.
  Archives D `6430b0c3385aef13cafc79bffa6ad9812774d3aaf1497b0f9102bb4c5b823d14`,
  R `452a18bd7e5e35b4233912d9d850c43e8cd9a1211571e2aec98e7c3c135f9ff4`.
  Host LLVM 23.1.8 et mêmes versions des fournisseurs : manifeste
  `6697fb28bd6219e625c2b9f8ef4d93aa95f7259a50247302f1d0802e37847744`,
  archive `b6f39f087bcb2518057db8e81903c933b40fc0b44511c842988a2bfd63cd6af3`.
  Tests C/C++/CMake, HTTP/1.1 gzip/Brotli/Zstd et Basic synthétique, HTTP/2
  h2c et TLS avec vérification du certificat, puis TLS fournisseur intégré
  + pin légitime + multi : tous réussis sur boucle locale, 46 octets exacts
  pour chaque HTTP/2. Les traces attestent les archives statiques exactes
  et aucune dépendance dynamique concurrente. Aucun test réseau externe,
  SMB/NTLM matériel ou serveur réel. Aucun export ni lock Kodi modifié.

Les résultats sont **logiciels de liaison**, pas une preuve d'exécution
Orbis. Le profil de compatibilité est qualifié pour la promotion logicielle
seulement, et doit ensuite être consommé et validé par Kodi #828. Il ne
remplace pas le 8.24.0 moderne. Aucun PKG, flux externe ou essai console
n'a été exécuté.

## 📡 librtmp 2.6 / API 0x020300 client statique

[Fournisseur générique](../toolchain/build-librtmp.sh), source [RTMPDump officielle](https://git.ffmpeg.org/rtmpdump.git) tag annoté v2.6, commit 138fdb258d9fc26f1843fd1b891180416c9dc575, archive Git canonique SHA-256 verrouillé ; signature non constatée. Bibliothèque LGPL-2.1-or-later, projet principal GPL : notices séparées conservées, fournir sources correspondantes et moyens de reliaison en redistribution statique. Aucun outil serveur ni exécutable publié. Ce fournisseur répond aux applications utilisant l'API librtmp, distincte de l'implémentation RTMP interne d'un moteur multimédia ; ne pas choisir deux implémentations concurrentes pour la même lecture.

Le profil client direct IPv4 compile RTMP et RTMPS standard avec OpenSSL Kit 3.5.10 et zlib exact ; depuis #414, SDK 1.4 et préfixe hôte source exacts, identité version/archives/deux headers comparée à celle d'OpenSSL à chaque build/packaging/test, PC/CMake exacts. L'ancien paquet reste lié à ses fournisseurs propres. Version tag/PC 2.6, valeur d'API amont inchangée RTMP_LIB_VERSION 0x020300 (2.3). L'en-tête fourni impose NO_CRYPTO pour exclure les extensions historiques propriétaires : disposition privée ABI différente du profil amont CRYPTO, tous les consommateurs doivent être recompilés avec ces en-têtes. TLS standard est intégrée indépendamment ; ni RTMPE, SWF verification, SecureToken hérité, authentification publication propriétaire, RTMPT/RTMPTS, SOCKS ou serveur ne sont disponibles. Protocole/port invalides et options non compatibles refusés, pas de repli RTMPS→RTMP ; identifiants ordinaires de connexion uniquement sur TLS, pas d'émulation de contrôles d'accès.

RTMPS exige un chemin de fichier CA absolu `LIBRTMP_CA_FILE` choisi explicitement par l'application ; TLS 1.2 minimum, certificat/nom DNS ou SAN IP contrôlés, SNI DNS, SSL_connect == 1 et X509_V_OK obligatoires ; aucune CA implicite. Ne pas modifier l'environnement de CA pendant les connexions. Padding de handshake via RAND_bytes obligatoire, pas de valeur aléatoire faible, journalisation de URL/auth/AMF ou des octets réseau non activée automatiquement. Connexion TCP avec délai monotone borné, état FD et non-héritage relus (SOCK_CLOEXEC atomique hôte), SOCK non bloquant vérifié pendant connect/poll/SO_ERROR puis retour bloquant vérifié ; délais de lecture/écriture socket configurés et erreurs visibles. La résolution IPv4 par getaddrinfo reste synchrone et non incluse dans le délai TCP ; pas de promesse de délai global d'un transfert/handshake. L'application doit gérer SIGPIPE selon sa politique POSIX et ne pas muter le fd en concurrence. Le transport réel Orbis reste non qualifié (#357). Pas de service permanent, flux tiers ni lecture protégée.

```bash
# Cible : MODE=debug/release, ZLIB_PREFIX=$SDK.
# Hôte : MODE=host, ZLIB_PREFIX=préfixe hôte source exact.
zlib_args=()
if [ "$MODE" = host ]; then zlib_args+=("$ZLIB_PREFIX"); fi
./toolchain/build-librtmp.sh "$MODE" "$SDK" "$ARCHIVE" "$OPENSSL_PREFIX" "$OUTPUT" "${zlib_args[@]}"
./toolchain/package-librtmp.sh "$MODE" "$SDK" "$OPENSSL_PREFIX" "$OUTPUT" "$ZLIB_PREFIX"
./toolchain/test-librtmp.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$OPENSSL_PREFIX" "$CREATE_FSELF" "${zlib_args[@]}"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$OPENSSL_PREFIX/lib/pkgconfig:$ZLIB_PC_DIR"
pkg-config --static --cflags --libs librtmp
```

```cmake
set(LIBRTMP_OPENSSL_ROOT "/chemin/openssl")
set(LIBRTMP_ZLIB_LIBRARY "/chemin/libz.a")
set(LIBRTMP_ZLIB_HEADER_DIR "/chemin/include")
find_package(librtmp 2.6 EXACT CONFIG REQUIRED PATHS "${LIBRTMP_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE LibRTMP::LibRTMP)
```

Sur WSL : H/D/R RC0, C/C++/CMake 3/3 vérification API/version et AMF original, ancre absente refusée avant socket. [Témoin indépendant RTMP/RTMPS](../toolchain/test-librtmp-host.c) strictement boucle locale, certificat synthétique SAN IP choisi, handshake simple, message connect AMF puis métadonnées originales 23 octets exacts et fermeture client/serveur complète (échange close_notify TLS et FIN). Deux connexions positives, aucun test de délai expiré forcé ni flux externe. Pas de négociation play/ConnectStream complète, décodage FLV, émission publication, résolution DNS réelle, vérification nom DNS cible ou lecture média qualifiée dans ce témoin. Six OELF D/R puis six depuis préfixes relocalisés, PC/CMake/fournisseurs et notices contrôlés. Aucun test PS4 réel, préfixes distincts du SDK actif.

Requalification #414 sur SDK 5b55519/zlib 1.4 et OpenSSL #402 : H/D/R RC0, C/C++/CMake 3/3 AMF/API avec ancre absente refusée avant socket, RTMP/RTMPS loopback handshake/connect+metadata 23 octets exacts et fermeture, six OELF D/R puis six depuis préfixes relocalisés. 17 fichiers D/R ; manifestes D 3e9896ef7772de8b3c898708498c45e3270b21054e9d3f45a6cd4ba21f77a06f et R eecfd4d8cf0d810ab95a2ba7308a21948f191c552803e8b2940f2ba232404580. Aucun changement de fonctionnalité ou de confiance, aucune promotion automatique.

## 🗃️ MariaDB Connector/C statique 3.4.12 — client SQL

**Qualification LLVM 23.1.8 (#590)** : reconstruction Debug/Release sur le SDK actif d0dc74a (manifeste 5126c8466e5e6f4a20872db1af9e19cb9936f6bbb6ee5bb2a1bb117de8c33884), OpenSSL 3.5.10 actif et zstd 1.6.0 attesté ; tests C/C++/CMake et refus des fermetures divergentes réussis dans les deux modes. Journal synthétique SHA-256 61676b52bfda99e960bcf43e452a88f346fcb0e7070f390e89de0505e5a0bbc2. Le paquet actif cible est `ps4-kit-mariadb/active/<mode>`; aucun nouveau test SQL hôte ni console.

[Fournisseur facultatif générique](../toolchain/build-mariadb.sh) pour les applications qui utilisent une base MariaDB/MySQL distante. [Source officielle 3.4.12](../toolchain/mariadb-connector-c.lock.json), SHA-256 publié exact et signature RSA vérifiée avec la clé `4C470FFFEFC4D3DC59778655CE1A3DD5E3C94F49` du keyserver public (confiance non certifiée localement), licence LGPL et notices des sources à préserver. Respecter les obligations de reliaison en statique et les licences de la fermeture. Aucun serveur, outil, binaire publié ni base utilisateur.

Profil statique, OpenSSL 3.5.10, zlib 1.4 et Zstd 1.6.0 exactement assortis au mode ; la qualification historique utilisait le SDK 1bec123. Pour une nouvelle construction D/R, le SDK réellement sélectionné est vérifié puis son identité est conservée jusqu’au conditionnement du préfixe, sans imposer l’empreinte historique. Les trois dépendances physiques restent contrôlées ; hôte sans fausse identité cible. Les préfixes historiques actifs sont conservés ; qualification 01/01/2027 05:29 (Paris), SDK dd7978e : construction H/D/R et témoins C/C++/CMake (ELF uniquement pour cible), marqueurs D/R exacts et hôte absent, refus sur port boucle locale hôte vérifié ; deux manifestes actifs inchangés. Aucun remplacement ni essai console. pas de zlib embarquée ni de recherche de dépendance hôte implicite. TCP, threads, API synchrones/asynchrones, colonnes dynamiques, plugins natifs mysql_native_password, caching_sha2_password, sha256_password, client_ed25519, PARSEC et compressions zlib/Zstd compilés. GSSAPI, dialog, cleartext, old password, remote I/O et chargement dynamique exclus. LOAD DATA LOCAL désactivé par défaut ; vérification certificat activée. Le consommateur fixe explicitement TLS obligatoire, ancre de confiance autorisée, hôte, port, délais et ses propres données ; ne jamais déduire une connexion sécurisée du seul profil compilé.

```bash
# Réutilise l’archive locale si vérifiée ; téléchargement uniquement si absente.
ARCHIVE=$(./ps4-kit source mariadb --archive "$ARCHIVE" --download)
toolchain/build-mariadb.sh "$MODE" "$SDK" "$ARCHIVE" "$OPENSSL" "$ZLIB" "$ZSTD" "$OUT"
toolchain/package-mariadb.sh "$MODE" "$OUT" "$OPENSSL" "$ZLIB" "$ZSTD"
# La recette de test accepte --elf-only à la place de CREATE_FSELF pour une liaison sans conditionnement exécutable.
toolchain/test-mariadb.sh "$MODE" "$SDK" "$OUT/prefix" "$OPENSSL" "$ZLIB" "$ZSTD" "$CREATE_FSELF"
```

Le préfixe fournit libmariadb.a, en-têtes `include/mariadb`, `libmariadb.pc` (utiliser `pkg-config --static` avec les quatre préfixes explicites) et `MariaDB::MariaDB` CMake CONFIG EXACT. Renseigner `MARIADB_OPENSSL_ROOT`, `MARIADB_ZLIB_ROOT` et `MARIADB_ZSTD_ROOT` ; manifestes, archives et profil contrôlés avant lien. L'[adaptation statique](../toolchain/mariadb-3.4.12-static-fd.patch) élimine la cible partagée et le chargement de plugins dynamiques ; les sockets neuves utilisent le helper commun de non-héritage et nonblocage avec relecture effective. Échec et fermeture visibles ; [#357](https://github.com/Nabouna32/PS4-Kit/issues/357) reste à prouver sur matériel. Le [correctif d'en-têtes publics](../toolchain/mariadb-3.4.12-public-headers.patch) installe le contrat de compression manquant et rend les types des colonnes dynamiques portables en C standard, sans changement ABI.

### 🧪 Qualification et limites

WSL le 28 décembre 2026 : H/D/R RC0 après correction de la collision de cible partagée, 80 objets compilés selon chaque profil. Hôte : version 30412, sécurité/options TLS (certificat par défaut et TLS obligatoire explicite), local-infile désactivé, plugins natifs/sha2/ed25519/PVIO/Zstd présents et plugin cleartext refusé, statement initialisé/libéré, colonne dynamique -42 exacte ; port loopback réservé sans serveur et connexion refusée (CR_CONNECTION_ERROR 2002, erreur non vide). H/D/R C/C++/CMake 9/9 puis répétition depuis paquets relocalisés ; six OELF D/R contrôlés par phase, traces de liaison des cinq archives exactes. Pas de connexion SQL réussie, serveur isolé absent, aucun identifiant réel. Authentification, requêtes, préparations distantes, transactions, compression sur fil, TLS/nom/CA et API asynchrones non exécutés. Aucun test PS4 réel, aucune activation applicative automatique ; voir la grille et #357.

Paquets permanents `ps4-kit-mariadb/8a00132e52a09696f49793817dfbe342afb25af3/{host,debug,release}`, manifestes H `60d0d2f48da0e6e6cd2ccf1b8ecfd12752838d37fa9439110fc37a9d05a4967f`, D `f6c71611a0de34e80ab364975286fcbe77ec30cb5905a4d6bb67c1d86f88a660`, R `f203431d54c2b563e483bfe5f1874657a9c37ea34b267737391e813758e8ec6e`. SDK actif inchangé.

### 🔁 Repack des en-têtes et qualification AVC (#550)

Le paquet #537 initial expose seulement `include/mariadb` : `<mysql.h>` fonctionne, mais `<mariadb/mysql.h>` échoue sans ajout d'un chemin externe (constaté hôte et Orbis). Le [repack](../toolchain/repack-mariadb-layout.sh) expose **les deux conventions** via `include` et `include/mariadb`. Le champ pkg-config includedir désigne la racine publique ; la fermeture statique reste identique. Pour un système de build qui exige une cible locale avec un autre nom, importer `MariaDB::MariaDB` CONFIG EXACT avec les trois racines requises, puis la relayer par une cible INTERFACE : ne pas rechercher seulement libmariadb.a ni reconstruire sa fermeture par approximation. Les définitions et comportements propres à l'application restent chez elle.

```bash
./toolchain/repack-mariadb-layout.sh "$MODE" "$OLD_PREFIX" "$NEW_PREFIX"
./toolchain/test-mariadb.sh "$MODE" "$SDK" "$NEW_PREFIX" "$OPENSSL" "$ZLIB" "$ZSTD" "$CREATE_FSELF" namespaced
# Vérifier aussi sans dernier argument pour la convention historique.
./toolchain/test-mariadb-layout-sdk.sh "$MODE" "$SDK_1BEC123" "$SDK_C9CEF58" "$OLD_PREFIX" "$NEW_PREFIX" "$OPENSSL" "$ZSTD" "$CREATE_FSELF"
```

[Preuve indépendante du repack](../toolchain/mariadb-layout-compatibility.json) : elle conserve l'identité de construction #537 et référence l'attestation AVC historique SHA e2c919be… sans la modifier. 30 fichiers par mode, uniquement `libmariadb.pc` et `MariaDBConfig.cmake` changent, 28 fichiers dont les archives et en-têtes identiques. Paquets permanents `ps4-kit-mariadb/1cfe29ce1ea45bce4369bf2d2023e522c92a59ac/{host,debug,release}`, manifestes H `74da52f7740bb3fcefa48da9c74b8202c83637442fb1c6465c9118e45af8d348`, D `5bba49280aaf622c9aa9a29293c2f03388bc14e45c5ed976067c9f7620b970ff`, R `1b1e0c0e64ce5c58c2a9b1915ca05dec217a663032c4bec96ea06c2afa77c80e`. La recette de construction reste épinglée à 1bec123 ; aucun retag ni modification SDK.

WSL 28 décembre 2026 : H/D/R 18/18 (deux conventions C/C++/CMake), puis 18/18 depuis préfixes relocalisés, 12 OELF D/R par phase. Reliaison c9cef58 séparée avec delta exact (2926 fichiers identiques, un en-tête ajouté) : 12/12 sondes D/R, archives originales intactes. Contrôle du chemin d'en-tête et des cinq archives sélectionnées. Refus CMake d'un manifeste OpenSSL altéré, d'une cible concurrente et d'un en-tête modifié ; ancien paquet #537 hôte encore utilisable avec la convention historique. API SQL ordinaires liées, options de délais lecture/écriture/connexion, TCP, désactivation de reconnexion implicite et échappement mémoire vérifiés ; contrôle natif Kit RC0.

### 🧪 Connexion SQL/TLS hôte isolée

Le [témoin SQL hôte](../toolchain/test-mariadb-sql-host.sh) utilise les cinq paquets Ubuntu 26.04 amd64 exacts du [verrou du serveur de test](../toolchain/mariadb-sql-host-fixture.lock.json), obtenus avec `apt-get download` et empreintes concordantes avec les métadonnées des dépôts signés. Les paquets (MariaDB 11.8.6, libaio et liburing) sont extraits dans un répertoire temporaire, **aucune installation système, aucun script d'installation, aucun service persistant**. Leur licence (serveur GPL et licences des dépendances) reste applicable ; aucun binaire serveur n'est distribué. Fournir le dossier des .deb attestés, puis :

```bash
./toolchain/test-mariadb-sql-host.sh "$MARIADB_HOST" "$OPENSSL_HOST" "$ZLIB_HOST" "$ZSTD_HOST" "$DEB_DIR" "$OUTPUT_NEUF"
```

Le script refuse l'exécution privilégiée, vérifie les empreintes des paquets et la fermeture du client, initialise un datadir synthétique neuf sans réseau, crée un compte limité à sa seule base, génère une CA et un certificat éphémères, puis lance le serveur sur loopback à un port éphémère. Vérifie que le listener appartient au processus créé avant connexion, fixe des délais, arrête les deux démarrages successifs et retire le répertoire temporaire (clés et base synthétique). Les journaux restent privés dans la sortie.

Un projet consommateur peut substituer son propre **témoin C++ de confiance**, en gardant exactement le même serveur, les contrôles de fermeture et le nettoyage :

```bash
./toolchain/test-mariadb-sql-host.sh "$MARIADB_HOST" "$OPENSSL_HOST" "$ZLIB_HOST" "$ZSTD_HOST" "$DEB_DIR" "$OUTPUT_NEUF" \
  --probe-cxx "$PROBE_CPP" --include-dir "$PROBE_INCLUDE"
```

Sans les deux options, le témoin C de référence reste inchangé. Le compilateur est fixé à `clang++-22`/C++20 pour le témoin externe, et les en-têtes et archives MariaDB sélectionnés restent vérifiés. Les options ne sont pas un bac à sable : employer uniquement du code de test maintenu et relu, sans réseau externe ni accès aux données du poste. Le source et le répertoire d'en-têtes sont explicites ; aucun argument libre de compilation ou binaire n'est accepté. L'empreinte SHA-256 du source compilé est conservée dans `probe-source.sha256`, et les chemins de compilation dans le journal privé de lien.

Le programme reçoit exactement quatre arguments : port TCP loopback, fichier CA éphémère, CA étrangère éphémère, puis mode `tls` ou `no-tls`. Il utilise uniquement le compte fictif et la base synthétique `kit_fixture` du témoin de référence ; ne pas y mettre de données/identifiants réels. Il doit rendre un code non nul à toute erreur, ne pas attendre une interaction, et vérifier explicitement les comportements attendus dans les deux modes. Distinguer les résultats du témoin consommateur de ceux du témoin C historique ; ils ne prouvent ni le produit entier ni une exécution Orbis.


Résultat hôte reproduit deux fois RC0 : connexion TLS avec CA et nom vérifiés, UTF-8/UTF-8mb4, résultats SQL et types/NULL exacts, transactions rollback/commit, statement paramétré (40+2=42), reconnexion et compression négociée ON (zlib via CLIENT_COMPRESS). Refus CA étrangère et mauvais nom 2026, mauvais mot de passe 1045, serveur sans TLS 2026. Deux essais initiaux de bootstrap isolé ont échoué sur syntaxe puis privilèges avant la correction dans un répertoire neuf ; aucun serveur utilisateur ni accès réseau externe.

Pour une application : choisir explicitement un hôte/port et une base autorisée, conserver le nom configuré pour vérifier le certificat (ne pas le remplacer par une IP non couverte), imposer `MYSQL_OPT_SSL_ENFORCE` et `MYSQL_OPT_SSL_VERIFY_SERVER_CERT` avec CA autorisée, vérifier les retours des options et la présence du cipher après connexion, définir des délais bornés et garder LOAD DATA LOCAL désactivé. Ne jamais retenter en clair ni replier implicitement vers une autre base, ne pas rejouer automatiquement une mutation dont le résultat est inconnu, ne jamais journaliser identifiants ou données. #357 reste la condition de qualification réelle des descripteurs sur Orbis. Aucune exécution PS4, opération SQL sur une base utilisateur, authentification sur serveur MySQL distinct, compression Zstd sur le fil ni API asynchrone démontrée.

## 🔐 libssh 0.12.2 client statique (SSH/SFTP)

Fournisseur générique LGPL-2.1-or-later et notices des trois sources externes compilées (bcrypt, Blowfish pour décodage de clés, sntrup public domain). [Version stable sécurité](https://www.libssh.org/2026/07/28/libssh-0-12-2-security-release/) du 28/07/2026, archive authentifiée par signature détachée de la clé officielle 88A228D89B07C2C77D0C780903D5DF8CFDD3E8E7. OpenSSL 3.5.10 et zlib 1.4 Kit exacts, SFTP et OpenSSL ML-KEM sondés/compilés ; ni serveur, ni commande de configuration, ni Pcap, ni GSSAPI/FIDO2, ni chiffrement « none ». Aucune référence aux fonctions d'exécution de processus ni définition des points d'entrée serveur vérifiés. La redistribution d'un produit lié statiquement doit respecter les obligations LGPL (notices, sources/patchs et possibilité de reliaison).

Le consommateur doit choisir explicitement nom d'hôte/compte, répertoire SSH et chemins absolus littéraux known_hosts/global_known_hosts ; aucun fichier d'identité ni agent SSH découvert, aucune configuration utilisateur/système automatique. Configuration fichier explicitement choisie uniquement, sans exécution de commande. Les options de la bibliothèque ne dispensent jamais le consommateur de vérifier la clé du serveur, puis seulement de s'authentifier ; pas de repli sur confiance désactivée. Le contrat #475 réutilise le helper FD Kit : troisième argument fcntl toujours fourni (0 en GETFD/GETFL), flags préservés et modifiés seulement si nécessaire, état relu. Les sockets TCP/Unix neufs doivent prouver leur non-héritage et, pour TCP, le non-blocage avant connexion ; fermeture unique et erreur principale/fermeture visibles en cas d'échec. Les descripteurs fournis explicitement par l'application restent sous son contrat. Le libc.a de SDK1bec123 et b72030c est strictement identique ; fcntl.lo lit toujours l'argument variadique même pour GETFL/GETFD. L'ancien paquet c45d54f reste immuable mais n'est pas utilisable en cible pour le transport : il contenait deux GETFL sans argument 0. Sonde getaddrinfo liée avec libSceNet sur Orbis, sans revendication d'exécution réelle ; limites FD #357 demeurent. Le profil cible ne promet aucun transfert tant que ce contrat matériel n'est pas qualifié.

```bash
./toolchain/build-libssh.sh "$MODE" "$SDK" "$ARCHIVE" "$OPENSSL" "$ZLIB" "$OUTPUT"
./toolchain/package-libssh.sh "$MODE" "$OUTPUT" "$OPENSSL" "$ZLIB"
./toolchain/test-libssh.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$OPENSSL" "$ZLIB" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$OPENSSL/lib/pkgconfig:$ZLIB/lib/pkgconfig" pkg-config --static --cflags --libs libssh
```

CMake : fixer LIBSSH_OPENSSL_ROOT et LIBSSH_ZLIB_ROOT, sélectionner libssh 0.12.2 EXACT CONFIG dans le préfixe et cible ssh::ssh. Contrôle des manifestes/archives transitives, pas de chemin de build imposé. SDK1bec123, recette 1952405, 22 fichiers attestés chacun (patch et helper FD exacts). Hôte C/C++/CMake 3/3 deux fois : clé éphémère générée en mémoire, import/export public et empreinte SHA256, fichier known_hosts synthétique dans répertoire isolé et comparaison de clé publique, options explicites, socketpair sans écoute avec non-héritage/non-blocage relus, shim contrôlé argument 0 et préservation de flags, setter ignoré → EIO et fermeture unique, symbole SFTP réellement lié. D/R six OELF puis six depuis préfixes relocalisés et tables dynamiques #442. Aucune connexion SSH, aucun serveur ni test de transfert SFTP, aucun secret utilisateur ni test PS4 réel. Il s'agit d'une qualification de fournisseur local et de liaison, pas du transport SSH complet.

libssh n'est pas libssh2 : API distincte, pas de remplacement silencieux d'un addon requérant libssh2. Dernière stable libssh2 1.11.1 (2024) avec correctifs de sécurité postérieurs non publiés ([suivi amont](https://github.com/libssh2/libssh2/issues/1925)) ; attendre une version sûre ou qualifier une branche spécifiquement. Le consommateur cURL SFTP reste un lot séparé, aucun ancien paquet promu.


## 📦 libnfs 5.0.2 — compatibilité Kodi Piers (#660)

Le fournisseur [libnfs 5.0.2](../toolchain/build-libnfs-5.sh) utilise l'archive source exacte déjà épinglée par Kodi Piers, [miroir Kodi](https://mirrors.kodi.tv/build-deps/sources/libnfs-5.0.2.tar.gz), SHA-512 vérifié. C'est une version de compatibilité, non la dernière branche : l'étude 8.x [#301](https://github.com/Nabouna32/PS4-Kit/issues/301) reste distincte. Un seul fournisseur dans chaque application, pas de liaison simultanée de deux ABI.

- Client statique seul, LGPL-2.1-or-later et définitions de protocole BSD ; outils GPL, exemples, documentation amont et tests distribués exclus de la compilation. Notices et obligations de reliaison statique conservées dans `share/licenses/libnfs/`.
- CMake amont utilisait des chemins d'installation absolus et ne transmettait pas les en-têtes publics. Destination relative, `libnfs::nfs` et pkg-config `libnfs=5.0.2` relocalisables ; SceNet explicite sur cible. Aucun changement de source de la bibliothèque, ni nouveau protocole annoncé.
- Hôte C/C++/CMake : parcours initialisation, NFSv3/v4, analyse d'URL synthétique, refus HTTPS et absence de socket connecté. D/R : 6 liens et OELF inspectés, 6 supplémentaires après déplacement des préfixes. SDK 958be85, LLVM 23.1.8. Aucune exécution cible, aucun montage, aucun serveur réel.

```bash
./toolchain/build-libnfs-5.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/test-libnfs-5.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

Les 22 artefacts par profil sont verrouillés par `share/libnfs-artifacts.sha256` (SHA-256 du manifeste) :

| Profil | Empreinte |
|---|---|
| host | `cda9cf688649d6ceaac40787dedca38466deab5758de3bdc068c6cafd5143ec9` |
| debug | `843df7077ddaae05bf9b965ff717873ba121108436a774941033e844022ee804` |
| release | `31ec59a01eff4f86e034dedae4f39a9ea6c615bf586d0616800b945439001672` |

Le préfixe autonome `ps4-kit-libnfs-5/active/<profil>` reste distinct du sysroot, et une adoption explicite par Kodi remplacera sa recette universelle. Le [suivi des validations PS4](a-tester.md) reste la référence pour transport, lecture, erreurs et reconnexion. La compatibilité binaire avec 8.x et les transports sécurisés ne sont pas déclarés ; aucun test matériel.

## 🔐 Mbed TLS 4.3.0 — fournisseur statique facultatif

[Publication officielle](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-4.3.0) du 16/11/2026, archive complète avec TF-PSA-Crypto, SHA-256 concordant avec l’actif GitHub et son fichier de contrôle. Notices Apache-2.0 ou GPL-2.0-or-later conservées. [Verrou source](../toolchain/mbedtls-4.3.lock.json) et [manifestes H/D/R](../toolchain/mbedtls-4.3-active.lock.json) ; 131 fichiers attestés par mode. Aucun changement de SDK de base, d’OpenSSL ou de GnuTLS. L’alias historique libmbedcrypto.a est un lien physique au même libtfpsacrypto.a, pas une seconde archive stockée.

🟢 Hôte : SHA-256 connu, appel PSA RNG, échange TLS 1.2 PSK en mémoire et refus d’une mauvaise clé ; certificats éphémères locaux, nom et CA corrects acceptés, autre nom et CA étrangère refusés. Aucun réseau ni ancre utilisateur. Le test du raccord Orbis refuse les résultats courts, nuls, excessifs et les erreurs du fournisseur de randomisation ; il n’évalue pas l’entropie réelle.

🔵 Orbis Debug/Release : liaison des témoins pkg-config et CMake dans le préfixe relocalisé. Le point d’extension officiel MBEDTLS_PSA_DRIVER_GET_ENTROPY utilise getrandom du Kit standard, exige la longueur intégrale, annule l’estimation et échoue sinon. Aucun repli ajouté. Le module réseau statique déclare explicitement SceNet, sans initialisation de module ni modification du démarrage. Aucun socket ouvert dans les témoins. Le fichier CMake et les .pc sont relocalisables ; pas de programmes, bibliothèques dynamiques ou tests amont installés.

🟢 01/01/2027 06:55 (Europe/Paris) : constructions isolées H/D/R et
témoins avec SDK bcac9dd (manifeste eecdddcf), 131 fichiers par profil,
manifestes H 78edfb97, D f4262490, R bc3a5ca7. Origine SDK réellement
choisie vérifiée avant/après, contrat de source, de licence et d'entropie
existant conservé. Hôte : PSK/TLS en mémoire, SHA-256, appel PSA RNG,
refus de clé incorrecte et raccord d'entropie simulé. Le vérificateur
reconnaît l'archive officielle sous source dans le verrou, et valide
les trois fournisseurs actifs historiques sans reconstruction. Aucune
promotion, aucun réseau ni test PS4.

⚪ Console : entropie système, horloge/certificats valides, connexion TLS réelle et dépendances des applications à qualifier avant usage de production. Aucun remplacement forcé des fournisseurs actuels. [#913](https://github.com/Nabouna32/PS4-Kit/issues/913).
