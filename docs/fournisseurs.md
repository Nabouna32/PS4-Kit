# 📦 Fournisseurs facultatifs PS4 Kit

> Version : 2.9 | Dernière mise à jour : 2027-01-02 13:16 (Europe/Paris)

[Accueil](../README.md) · [Vue d’état](README.md) · [Produire un SDK](sdk-llvm22.md) · [Intégrer une application](integration.md) · [Essais PS4](a-tester.md)

Les fiches ci-dessous décrivent les composants facultatifs, leurs recettes, sources, licences, identités de paquets, profils et preuves exactes. Ils restent distincts du sysroot : sélectionner uniquement les manifestes et combinaisons attestés. Une liaison Orbis n’est pas une validation sur console. Le [contrat des descripteurs](sdk-llvm22.md#-contrat-descripteurs-posix-opt-in-357) et la [compatibilité des exports](sdk-llvm22.md#-export-additif-session-avc-et-compatibilité-bornée) restent dans le guide SDK.

### 🔁 Réutiliser une bibliothèque statique sans recompilation

Le [contrôle commun de transition](../toolchain/verify-sdk-static-transition.py) compare deux exports effectivement vérifiés. Il distingue les entrées ABI/compilation, les objets du runtime qui nécessitent un nouveau lien, et les outils de packaging. En cas d’en-tête changé, il examine conservativement les inclusions directes et transitives du SDK et les sources archivées identifiées par SHA-256. Si une entrée est potentiellement utilisée ou une modification inconnue survient, il ne déclare pas la bibliothèque réutilisable. La provenance du fournisseur reste celle de sa fabrication : une transition favorable exige encore un lien réel du consommateur. Les recettes et dépendances propres au fournisseur restent à vérifier par leur contrat existant.

Le fichier généré PS4KitConfig.cmake est un contrat CMake du consommateur. Sa modification seule ne force pas à reconstruire des bibliothèques statiques qui ne l’utilisent pas : la transition vérifie aussi les références au nom de package, aux cibles et aux aides CMake dans les entrées attestées. Le préfixe d’un nom d’en-tête distinct (par exemple ps4kit-fd.h) n’est pas à lui seul une consommation du package CMake. Une référence au contrat ou une source non attestée nécessite une qualification réelle plutôt qu’une présomption de compatibilité. Voir #991.

Les en-têtes publics sous `include/ps4-kit/` et `include/orbis/` sont résolus selon leur nom qualifié : `ps4-kit/memory.h` ne désigne ni `<memory.h>` ni `<memory>`, et `orbis/_types/Np.h` ne désigne ni un en-tête local np.h ni un identifiant np. La recherche suit les inclusions qualifiées et les inclusions relatives entre en-têtes, conserve la règle prudente d'origine pour les autres en-têtes et refuse les entrées utilisant directement le sous-répertoire namespacé comme racine de recherche. Une macro dont le nom désigne un en-tête ou un répertoire d'inclusion reste contrôlée; une constante runtime telle que `MARIADB_PLUGINDIR` n'est pas prise pour un chemin d'inclusion. La transition du seul en-tête memory.h (#1002) passait auparavant par 1 456 jetons et confondait le mot version du Makefile FFmpeg ; elle utilise maintenant trois jetons pertinents. Le lien consommateur reste nécessaire. Voir #1004.

Les résolveurs du Kit consultent ce contrôle lorsque l’identité exacte/additive ne correspond plus. Le résultat `relink_required` distingue une archive conservée d’une archive compilée sur le SDK courant, sans altérer la provenance. À la promotion du SDK, seuls les manifestes historiques vérifiés (petits fichiers JSON) sont conservés dans le cache ; aucune copie du SDK n’est nécessaire à ce contrôle. Les archives de construction peuvent être identifiées en SHA-256 ou SHA-512. Le lien consommateur reste obligatoire ; une source ou entrée inconnue n’est pas déclarée compatible.

**#1023 : faux blocage FFmpeg et coût du contrôle.** L’archive FFmpeg 9.1 exacte (SHA-256 1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433) ne consomme aucun des quatre en-têtes Orbis modifiés entre les exports précédents et f8eece7. Le diagnostic visait libavcodec/libxeve.c : son champ imgb->np n’est pas une inclusion de Np.h. Les inclusions Orbis directes/transitives, les chemins de recherche non standard et les macros de chemins restent détectés ; le test reproduit le champ innocent et les vrais refus. La recherche préfiltre désormais par sous-chaîne d'octets avant d'appliquer les mêmes expressions de délimitation précompilées. Sur cette archive de 11 025 fichiers et les mêmes jetons déjà corrigés, contrôle direct 19,485 → 1,293 s sur le poste, résultat identique (mesure locale, pas une garantie de durée sur d'autres archives). FFmpeg Debug et Release conservent leurs manifestes originaux et exigent une nouvelle liaison consommatrice, pas une reconstruction arbitraire. Aucun test PS4.

Premier cas vérifié, 01/01 : de `8bf362e` à `5db8c3d`, le delta ABI verrouillé reste identique ; 251 fichiers de l’archive source libplist 2.9.1 ne référencent aucun des trois en-têtes ajoutés/modifiés. Le résultat est `relink_required`, pas une autorisation de réétiqueter les archives ni une preuve de fonctionnement console. Les cas futurs de modifications réelles des entrées doivent déclencher uniquement les reconstructions correspondantes.

🟢 01/01/2027 07:10 (Europe/Paris) : audit du SDK 8d2fc0c, 98 familles et
245 paquets inventoriés. Les 18 refus explicites de consommation ont
été résolus par reconnaissance du SHA réellement attesté, sans
reconstruction : le nom local peut inclure une version, une autre
longueur de commit ou le nom de famille Kit ; liens Gitiles reconnus.
Les recherches restent limitées aux deux répertoires d'archives
canoniques et aux noms liés à la source/famille. Un fichier différent
n'est jamais accepté. Sept archives réellement absentes ont été
récupérées une fois, 29 417 075 octets au total ; aucune copie des
archives déjà présentes. Highway : seule la référence Markdown autonome
à un dépôt GitHub externe JPEGenc est écartée, les références aux
en-têtes et les fichiers de compilation restent analysés.
SDL2 : les 329 fichiers préparés locaux et leur reçu exact, inventorié
dans le paquet, sont vérifiés avant analyse ; la source EGL locale est
reconnue uniquement par son empreinte attestée. Ces deux familles
conservent leurs archives. Les profils cibles des familles concernées
sont compatibles pour une nouvelle liaison, aucun résultat PS4 ni
reconstruction inutile revendiqué.

🟢 01/01/2027 07:25 (Europe/Paris) : export 2de0b58, manifeste
a5f81e3df6385a98d9ef1ca7efce9a80592a2f267179d2ab59e9946951e35081.
Les seules entrées modifiées sont link-wraps.txt, les deux kit-core.o et
cmake/application.cmake ; le pilote lit les wraps uniquement à l'édition
des liens. Une bibliothèque statique qui utilise le helper applicatif
n'est pas déclarée compatible sans preuve : le contrôle cherche
application.cmake et ps4_kit_app dans ses sources. Les huit familles
FFmpeg, FreeType riche, AVIF, libffi, Matroska, Mbed TLS, SDL2 et EGL
ont passé la résolution D/R ou la transition statique sur ce delta,
sans reconstruire leurs archives. Nouvelle liaison du consommateur
requise ; pas de test PS4 pour ce lot.




## 🎬 Auxiliaires AVC GPL communs

Le [composant optionnel](../components/avc-gpl/README.md) et son générateur sont la source canonique des six en-têtes communs. Le paquet historique publié avant le marqueur générique header-only est reconnu par sa fermeture **exacte** : 11 fichiers avec le manifeste, SHA-256 `2cf387bbba4eac8fc1e5a6afdfe32ce844cb04fac6482244310ae9bf7a1328f4`. Aucun paquet actif modifié, aucun assouplissement du contrôle de promotion générique ; une métadonnée ou un en-tête réattesté mais divergent est refusé. Licence GPL distincte du SDK MIT ; à sélectionner explicitement seulement pour une application compatible.

```bash
./ps4-kit info "$SDK" --provider avc-gpl --pkg-config-args debug
```

Le module pkg-config `ps4-kit-avc-gpl` fournit les en-têtes, pas une archive ni une configuration CMake. Les preuves de décodage Orbis réel restent celles de chaque application.

## 🎞️ Matroska 1.7.2 et EBML 1.4.7

**État : 🟢 Hôte et liaisons Orbis D/R qualifiés ; ⚪ exécution matérielle.** Fournisseur indépendant, utilisé par VLC pour le démuxeur natif MKV. Les [sources et preuves](video-codecs.md#-libebml-147-et-libmatroska-172) et les manifestes restent canoniques dans la documentation vidéo. Après qualification, `ps4-kit-matroska/active/{host,debug,release}` fournit les deux archives ; les arguments SDK info sélectionnent aussi l’UtfCpp 4.2.1 exact, sans rechercher un paquet hôte.

```bash
./ps4-kit info "$SDK" --provider matroska --cmake-args debug
./ps4-kit info "$SDK" --provider matroska --pkg-config-args debug
```

CMake : `find_package(Matroska 1.7.2 EXACT CONFIG REQUIRED)` et `Matroska::matroska`. pkg-config : `libmatroska` (fermeture statique EBML).

## 🔐 Mbed TLS 4.3.0 — TLS/PSA indépendant

**État : 🟢 Hôte et liaisons Orbis D/R qualifiés ; ⚪ entropie/TLS en console.** Préfixe actif indépendant `ps4-kit-mbedtls/active/{host,debug,release}` ; le [contrat réseau](network-contract.md#-mbed-tls-430--fournisseur-statique-facultatif) précise les sources, tests et limites. Pas de remplacement automatique d’OpenSSL ou GnuTLS dans Kodi/VLC.

```bash
./ps4-kit info "$SDK" --provider mbedtls --cmake-args debug
./ps4-kit info "$SDK" --provider mbedtls --pkg-config-args debug
```

CMake : `find_package(MbedTLS 4.3.0 EXACT CONFIG REQUIRED)` et `MbedTLS::mbedtls`. pkg-config : `mbedtls` en statique ; les métadonnées Orbis déclarent SceNet. Aucun service lancé ni initialisation de module imposée par le fournisseur.

## 🔐 Libsodium 1.0.23 stable — cryptographie portable

**État : 🟢 Hôte et liaisons Orbis D/R qualifiés ; ⚪ exécution matérielle.**
Le [chantier #882](https://github.com/Nabouna32/PS4-Kit/issues/882)
fournit une API cryptographique facultative, indépendante d'OpenSSL et de
Kodi. [Source officielle stable](https://download.libsodium.org/libsodium/releases/),
archive 2,15 Mo verrouillée, signature Ed25519 classique Minisign 0.12
et commentaire signé vérifiés avec la clé publiée. La signature
post-quantique distincte n'a pas été vérifiée. Le lien stable amont peut
évoluer : conserver l'archive exacte du [verrou](../toolchain/libsodium.lock.json) ;
un autre SHA est refusé, jamais remplacé silencieusement.

### Contrat de ce profil

- Profil amont minimal haut niveau : hachage, AEAD, Ed25519, Argon2,
  KEM hybride X-Wing et signatures ML-DSA notamment. APIs bas niveau
  optionnelles et anciennes exclues ; pas de revendication d'accélération.
- Implémentations portables sans assembleur spécifique ; aucune LTO.
  Les **tests hôtes** officiels passent (88/88), dont KEM et ML-DSA.
- Sur Orbis, générateur par défaut du Kit `getrandom` par morceaux
  de 256 octets, huit tentatives au plus sur interruption par morceau.
  Échec ou lecture courte : arrêt explicite via `sodium_misuse`. Aucun
  générateur secondaire intégré ni repli faible ; le consommateur doit
  initialiser Sodium avant les threads. L'entropie réelle reste à vérifier.
- Mémoire protégée et verrouillée **non qualifiée** : `sodium_malloc`,
  `sodium_allocarray`, `sodium_mprotect_*`, `sodium_mlock` refusent
  explicitement sur Orbis (ENOSYS), pas de mémoire non protégée
  substituée. Garanties de verrouillage/dump non revendiquées ; les
  buffers ordinaires appartiennent à l'application, avec effacement
  explicite par le chemin volatile amont. L'hôte conserve le comportement
  amont. Aucun usage de secret utilisateur dans les essais.
- Licence ISC, AUTHORS et avis exacts des fichiers source (dont BSD/CC0)
  conservés, texte CC0-1.0 inclus. Pas de redistribution binaire ici.

| Profil | Fichiers | Octets logiques |
|---|---:|---:|
| Hôte | 93 | 1 102 427 |
| Debug | 93 | 3 877 736 |
| Release | 93 | 1 198 642 |

[Recette](../toolchain/build-libsodium.sh) · [Manifestes H/D/R](../toolchain/libsodium-active.lock.json)
· [Témoins](../toolchain/test-libsodium.sh) · [Défaillances simulées](../toolchain/test-libsodium-orbis.py).

~~~bash
./ps4-kit source libsodium --archive "$ARCHIVE" --download
./ps4-kit port libsodium --sdk "$SDK" --archive "$ARCHIVE" --output "$CANDIDATE"
~~~

Cette commande prépare un candidat unique H/D/R, lance les tests hôtes
et ne promeut rien implicitement. La nouvelle construction cible vérifie le SDK fourni, puis le paquet atteste cette même empreinte réelle, sans exiger celle du SDK historique. Le profil hôte ne prétend pas avoir lié le SDK Orbis. Les sources, le patch et les notices restent épinglés. Qualification 01/01/2027 04:56 (Paris), SDK 5e2a921 : 88/88 tests amont hôte, C/C++/CMake H/D/R et seconde construction Ninja sans travail ; marqueur hôte absent, D/R identiques au manifeste réel. Trois manifestes actifs inchangés ; candidat isolé retiré après preuve, aucun remplacement ni essai console. Après promotion attestée, utiliser
`ps4-kit-libsodium/active/{host,debug,release}`. Les arguments exacts sont
générés par `./ps4-kit info "$SDK" --provider libsodium --cmake-args debug`
ou `--pkg-config-args debug`.

~~~cmake
find_package(Sodium 1.0.23 EXACT CONFIG REQUIRED)
target_link_libraries(application PRIVATE Sodium::sodium)
~~~

Témoins C/C++/CMake : SHA-256 connu, chiffrement et refus des données
modifiées, signature, Argon2, KEM et ML-DSA sur buffers synthétiques ;
trois exécutions hôte et six liaisons Orbis, deuxième Ninja sans travail.
D/R : symboles et refus du générateur interne non déclaré contrôlés,
pas d'exécution cible. Six parcours d'échec de la branche Orbis réelle
exercés avec doubles hôtes (interruption persistante, EIO, lecture
courte, zéro, EAGAIN et libération invalide), sans matériel. [Grille ⚪](a-tester.md#-cryptographie-portable-libsodium-882).

## 🌐 Libevent 2.1.13 — boucle d'événements

**État : 🟢 Hôte et liaisons Orbis D/R qualifiés ; ⚪ exécution matérielle.**
Le [chantier #872](https://github.com/Nabouna32/PS4-Kit/issues/872)
ajoute la [version officielle stable](https://github.com/libevent/libevent/releases/tag/release-2.1.13-stable)
(BSD-3-Clause). Cette bibliothèque générique sert aux applications à événements,
timers, buffers, sockets et HTTP ; elle ne remplace pas un service Kodi.

| Profil | Fichiers | Octets logiques |
|---|---:|---:|
| Hôte | 48 | 1 475 453 |
| Debug | 48 | 3 180 881 |
| Release | 48 | 1 400 639 |

- Core, extra (HTTP/DNS/RPC), pthreads et archive combinée historique.
  Ne pas mélanger archive combinée et composants modulaires.
- Orbis : poll/select, descripteurs du Kit et entropie système getrandom ;
  échec explicite, aucun PRNG de secours. SceNet est dans la fermeture statique.
  kqueue/epoll/eventfd et créations atomiques non qualifiées restent exclues.
- Outil event_rpcgen.py hôte uniquement ; composant TLS/OpenSSL absent,
  sans repli silencieux. Pas de service lancé par le SDK à l'installation.

[Source et licence](../toolchain/libevent.lock.json) · [Manifestes H/D/R](../toolchain/libevent-active.lock.json)
· [Recette](../toolchain/build-libevent.sh) · [Témoins](../toolchain/test-libevent.sh)
· [Erreurs Orbis simulées](../toolchain/test-libevent-orbis.py).

```bash
./ps4-kit source libevent --archive "$ARCHIVE" --download
./ps4-kit port libevent --sdk "$SDK" --archive "$ARCHIVE" --output "$CANDIDATE"
```

La commande produit un candidat H/D/R hors SDK sans promotion automatique.
Après promotion, le préfixe stable est
`ps4-kit-libevent/active/{host,debug,release}`.
Utiliser `./ps4-kit info "$SDK" --provider libevent --cmake-args debug`
ou `--pkg-config-args debug`. CMake :

```cmake
find_package(Libevent 2.1.13 EXACT CONFIG REQUIRED COMPONENTS core extra pthreads)
target_link_libraries(application PRIVATE libevent::extra libevent::pthreads)
```

pkg-config : `libevent_extra libevent_pthreads` avec `--static`,
ou `libevent` pour l'archive combinée.
Hôte : timers annulation/reprise, notifications, buffers, HTTP loopback
éphémère avec contenu exact, base DNS sans serveur et entropie ; poll/select
explicitement sélectionnés. D/R : C, C++, CMake et legacy liés et inspectés.
Les erreurs de classification de descripteur et d'entropie sont testées
sur hôte par les branches exactes du correctif avec doubles, pas sur console.
Le composant TLS inexistant est refusé. Les 12 témoins passent également après déplacement des trois préfixes sans copie. [Essai réel ⚪](a-tester.md#-boucle-dévénements-libevent-872).

## 🧪 Profils hôtes libplist et LCMS2 (#878)

Libplist 2.9.1 et Little CMS 2.20 : réutilisation des paquets hôtes
déjà construits et qualifiés, avec les mêmes sources, notices et
correctifs que les D/R actifs. Les
[manifestes libplist](../toolchain/libplist-active.lock.json) et
[manifestes LCMS2](../toolchain/lcms2-active.lock.json) fixent les trois
profils ; aucun ELF cible ou fournisseur D/R ne change.

| Hôte | Fichiers vérifiés | Octets logiques |
|---|---:|---:|
| libplist | 28 | 469 242 |
| LCMS2 | 17 | 940 127 |

Les témoins C/C++/CMake actuels passent sur les deux archives hôtes,
dont Unicode/MLU et les erreurs d'entropie libplist. Préfixes
`ps4-kit-libplist/active/host` et `ps4-kit-lcms2/active/host`
après ajout atomique sous garde, sans reconstruire ni dupliquer les
bibliothèques. La preuve AVC historique LCMS2 reste exacte : seule
la relocalisation hôte a4df7d8 est autorisée par le résolveur, pas les
cibles D/R anciennes. Les essais Kodi doivent désormais compiler ses
véritables en-têtes natifs, pas réappliquer les patches historiques.
Aucun test matériel ni service réseau.

## 📦 libzip 1.12.1 — créer et modifier des archives ZIP

**État : 🟢 Hôte et liaisons Orbis D/R qualifiés ; ⚪ exécution matérielle.**
Le [chantier #865](https://github.com/Nabouna32/PS4-Kit/issues/865) complète
libarchive (profil lecture) pour les applications qui doivent exporter
ou modifier des ressources ZIP. [Release officielle 1.12.1](https://github.com/nih-at/libzip/releases/tag/v1.12.1),
SHA-256 publié contrôlé ; licence BSD-3-Clause et notice SipHash CC0
conservées dans chaque paquet. Aucun changement de Kodi ni duplication de
zlib : fournisseur unique 1.4 du Kit (trois fichiers attestés).
Le [chantier #867](https://github.com/Nabouna32/PS4-Kit/issues/867) enrichit
ce même fournisseur, avec BZip2 1.0.8, XZ/liblzma 5.8.5 et Zstd 1.6.0
existants : neuf manifestes H/D/R exacts, aucune archive supplémentaire copiée.

### Contrat du profil

- Stockage sans compression, Deflate, BZip2, LZMA, XZ et Zstd : lecture et écriture.
- Bornes LZMA : mémoire décodage 64 Mio, encodeur 128 Mio estimés par liblzma.
  Zstd : fenêtre décodage maximale 64 Mio, niveau compression maximal 9.
  Le dépassement renvoie ZIP_ER_MEMORY ; pas de repli silencieux. Ces bornes
  ne limitent pas la taille totale décompressée, qui relève de l’application.
- AES exclu ; chiffrement historique amont non qualifié. Aucun contenu tiers
  ni protection contournée.
- SipHash et les noms temporaires utilisent `getrandom` exact, sans repli PRNG
  en cas de panne. Échec explicite de l’ouverture ou de l’écriture.
- Les sondes CMake des fonctions C11 sécurisées vérifient également leur
  déclaration, pas seulement la présence d’un symbole de stub Orbis.

| Profil | Fichiers | Octets logiques |
|---|---:|---:|
| Hôte | 13 | 393 547 |
| Debug | 13 | 1 750 014 |
| Release | 13 | 426 000 |

[Verrou de source](../toolchain/libzip.lock.json) · [Manifestes de qualification](../toolchain/libzip-active.lock.json)
· [Recette](../toolchain/build-libzip.sh) · [Témoins](../toolchain/test-libzip.sh).
Nouvelle construction libzip : SDK D/R vérifié et empreinte réellement enregistrée, profil hôte sans fausse liaison cible ; les quatre fournisseurs de compression restent vérifiés exactement. Comme Theora et Sodium, le résolveur lit l’identité réelle du paquet qualifié, authentifiée par son manifeste actif, plutôt que celle du verrou historique de source. Une identité cible absente ou non attestée est refusée ; la compatibilité effective demeure obligatoire. Qualification 01/01/2027 05:16 (Paris), SDK 1b5ac65 : neuf résolutions réelles des anciens paquets Theora/Sodium/libzip H/D/R et nouveaux témoins libzip H/D/R, C/C++/CMake, zlib/codecs concurrents refusés, fenêtres excessives et erreurs d’entropie vérifiées sur hôte. Marqueur SDK H absent, D/R réel ; neuf manifestes actifs inchangés. Aucun remplacement ni essai console.
Préfixe de consommation stable `ps4-kit-libzip/active/{host,debug,release}`,
après promotion attestée des trois paquets.

~~~bash
./ps4-kit info "$SDK" --provider libzip --cmake-args debug
./ps4-kit info "$SDK" --provider libzip --pkg-config-args debug
~~~

~~~cmake
find_package(libzip 1.12.1 EXACT CONFIG REQUIRED)
target_link_libraries(application PRIVATE libzip::zip)
~~~

CMake transmet les quatre racines attestées ; zlib identique existant est
conservé et une racine étrangère refusée. Les archives, en-têtes et configs
des trois codecs sont vérifiés avant inclusion. pkg-config : `libzip` avec
`--static` et les quatre dépendances exactes. Hôte : 4096 octets originaux
relus après création, annulation et remplacement, six méthodes ; trois
niveaux hors budget et quatre fautes d’entropie refusées sans fichier résiduel.
Deux fenêtres valides (1 Mio) décodées ; deux fenêtres excessives (128 Mio,
LZMA et Zstd) refusées avec ZIP_ER_MEMORY. D/R : C, C++ et CMake liés
et ELF inspectés, mêmes vérifications après déplacement.
Aucune exécution cible, aucun PKG. La procédure réelle est dans la
[grille PS4](a-tester.md#-archives-zip-modifiables-865).

## 🎬 libtheora 1.2.0 — codec vidéo Xiph

**État : 🟢 Hôte/Orbis Debug/Release qualifiés ; ⚪ exécution matérielle.**
Le [chantier #863](https://github.com/Nabouna32/PS4-Kit/issues/863) fournit
le codec vidéo Theora autonome pour les applications qui n'ont pas besoin
de FFmpeg. Source officielle [Xiph](https://www.xiph.org/downloads/),
SHA-256 publié vérifié, licence BSD-3-Clause et notice conservée.
Réutilise libogg 1.3.6 active du Kit (manifestes H/D/R épinglés) ;
aucune copie d'Ogg, aucune modification du lecteur Kodi.
Encodeur/décodeur modernes et API historique statiques ; optimisations
x86 amont compilées, exemples, outils et documentation générée exclus du
paquet. Aucune dépendance Vorbis, SDL, TIFF ou PNG dans les imports des
archives vérifiées. Pas de revendication d'accélération matérielle.

| Profil | Fichiers | Octets logiques |
|---|---:|---:|
| Hôte | 19 | 868 674 |
| Debug | 19 | 3 011 003 |
| Release | 19 | 902 173 |

Les trois manifestes et la fermeture Ogg sont attestés dans
[libtheora-active.lock.json](../toolchain/libtheora-active.lock.json).
Le chemin de consommation est le préfixe stable
`ps4-kit-libtheora/active/{host,debug,release}` après promotion qualifiée.
Les [recettes](../toolchain/build-libtheora.sh) construisent uniquement
le profil choisi, avec la source et la fermeture Ogg épinglées. La nouvelle construction D/R vérifie et enregistre le SDK réellement sélectionné, sans exiger son ancienne empreinte ; le profil hôte ne déclare pas de liaison au SDK Orbis. Les trois fournisseurs actifs historiques restent inchangés. Qualification 01/01/2027 05:03 (Paris), SDK 83a2e51 : trois constructions témoins H/D/R, C/C++/CMake et API historique vérifiés ; exécution uniquement hôte, Ninja zéro travail, fermeture et archives Ogg exactes. Six manifestes actifs (Theora/Ogg) inchangés ; aucune promotion ni exécution console.

~~~bash
./ps4-kit info "$SDK" --provider libtheora --cmake-args debug
./ps4-kit info "$SDK" --provider libtheora --pkg-config-args debug
~~~

~~~cmake
find_package(Theora 1.2.0 EXACT CONFIG REQUIRED)
target_link_libraries(application PRIVATE Theora::theoraenc)
# Theora::theoradec pour décoder uniquement ; Theora::theora pour l'API
# historique, ne pas lier ce dernier avec les deux archives modernes.
~~~

Les témoins C/C++/CMake et API historique passent sur hôte, puis sont
liés et inspectés en Debug/Release ; mêmes résultats après relocation
(24 exécutions/liaisons de témoins au total, dont 8 hôte et 16 ELF Orbis).
La mire YUV originale de 32×32 en mémoire vérifie les trois en-têtes,
l'encodage, le décodage, les dimensions et des valeurs de couleur dans
une tolérance de compression. Les traces attestent les archives exactes,
aucune archive Theora concurrente, et le second build Ninja n'a aucun
travail. Aucun PKG, test PS4 ni contenu tiers.

## 🔧 SDL2 2.32.10 — fournisseur actif

**État : 🟢 fournisseur actif, compilé et lié pour Orbis D/R ; ⚪ exécution matérielle.**
Le [chantier #791](https://github.com/Nabouna32/PS4-Kit/issues/791)
a activé la version classique 2.32.10. Le SDK de base conserve SDL 2.0.9
uniquement pour la compatibilité des applications existantes. Le [tag officiel](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10)
`5d249570` et le [port PS4 public](https://github.com/orbis-ports/SDL2/tree/8967814a1e2c1a7ffd9da5c3eb8ffbeec4aed81a)
`8967814` diffèrent de 17 fichiers (un commit). Aucun sysroot tiers ou code NDA.

### 📚 Sources et notices

[Verrou de sélection](../toolchain/sdl2-orbis-source.lock.json) : 328 fichiers
textuels (6 676 763 octets), blobs Git et tailles exacts, inventaire SHA-256
`df8d26939dd08330cd1bec54b43c019d6be0910610e41235c67bcf2972b9521f`.
Aucune archive complète, démonstration ni média SDL acquis. Le dernier
ajout est la licence BSD-3-Clause de yuv2rgb (un blob de 1 480 octets),
nécessaire aux distributions binaires ; tous les autres fichiers restent
identiques. La [recette des notices](../toolchain/sdl2-notices.py) conserve
le texte Zlib, les blocs originaux complets (Sun/fdlibm, Valve, Khronos,
MIT, BSD, CC0 et autres attributions), la licence yuv2rgb, le texte
Apache-2.0 standard (`cfc7749b…`) et la licence Kit. Bundle des notices
49 840 octets SHA-256 `a749262b5d7e63ee2cc9d6bab8cc7f45f05f8a6004e317e29a5f232c5cbd29fb`.
Aucune redistribution binaire effectuée.

### 🧩 Pilotes

| Domaine | Qualification logicielle | Limites |
|---|---|---|
| Audio | Possession du port, configuration obligatoire, arrêt sur erreur, close unique. | Sortie sonore et redémarrage matériel à vérifier. |
| Manette | Ports exclusifs, axes centrés, mapping DS4, vibrations, hotplug et login/logout simulés, erreurs sans faux retrait. | Capteurs, coordonnées tactiles et batterie non qualifiés. |
| EGL | Demandes strictes, fenêtre du Kit, suivi 16 contextes, détachement/destruction/terminaison contrôlés, refus après libération incertaine. | Présentation et réinitialisation natives à vérifier ; focus/messagebox natifs non qualifiés. |
| Autres | Backends amont déclarés, sans promesse de support matériel. | Système de fichiers, chargement dynamique, haptique et périphériques hors des pilotes qualifiés à examiner. |

Le [préparateur versionné](../toolchain/prepare-sdl2.py) atteste chaque
fichier, refuse les mutations locales et conserve les inodes/dates
inchangés lors de l'échange atomique. Un seul workspace, un profil
Debug et, au jalon de qualification, Release. Les doubles exécutent de
vrais fragments des pilotes sur hôte (ASan/UBSan), pas le firmware.

### 🧪 Construire et vérifier

```bash
./ps4-kit source sdl2-orbis --directory "$SDL_SOURCE" --download
PS4_KIT_DISK_GUARD=required python3 -B scripts/disk_guard.py \
  --kit-build --dest "$WORK" --peak-bytes 1000000000 -- \
  python3 -B toolchain/qualify-sdl2-provider.py "$SDK" "$SDL_SOURCE" "$WORK"
```

La commande vérifie la source, réutilise les deux builds, prépare un
candidat D/R attesté et ne le publie localement qu'après six liaisons
(C, C++ et pkg-config pour chaque profil). Un candidat existant doit
être identique ; pas de remplacement implicite. Les préfixes ne
contiennent aucun chemin hôte dans leurs archives, grâce aux mappings
du compilateur ; une reconstruction D/R unique a validé cette correction
et le second Ninja ne recompile rien.

| Profil | Taille archive | SHA-256 |
|---|---:|---|
| Debug | 5 705 220 | `9b95b87d7fff762cb6a18e0ec4c36d4d670e84a29eb64d4bec84eb2f871b0348` |
| Release | 1 922 252 | `9b7902d48e0d508fdc901ed5a84cdea14a3e3a17a2ce063cc9f39e967a71046f` |

94 fichiers par profil ; manifestes D
`b4a6cd7e461a9985d3faea3613195c8ff17860a986c9c5bcbe7601c294447bdc`
et R `a3ed7dcc86a68d0137f17a16994de2d1222367b275d4633a866168caebfe578f`.
Chaque paquet contient le verrou source canonique `share/sdl2.lock.json`,
le reçu de préparation, le manifeste de build, l’identité SDK
`share/sdk-manifest.sha256` et les notices. La mise au format du fournisseur
ne recompile aucune unité SDL2 ; les six liaisons sont à nouveau vérifiées. SDK LLVM 23.1.8 actif et manifeste
SDK attesté, sans imposer un verrou de consommation à une révision
particulière. Six liaisons et relocalisation contrôlées : trois pilotes
réellement liés, ancien SDL exclu, ELF Orbis contrôlés.

### 🔌 Consommer le fournisseur

```cmake
find_package(SDL2 2.32.10 EXACT CONFIG REQUIRED
  PATHS "${SDL2_PREFIX}/lib/cmake/SDL2" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE SDL2::SDL2-static)
```

Passer le préfixe actif D/R indiqué par `./ps4-kit info "$SDK" --provider sdl2`
avec le toolchain et le profil correspondant, ou utiliser directement les
arguments générés par `--cmake-args debug` / `--pkg-config-args release`. La cible alias `SDL2::SDL2` est
également disponible, ainsi que `sdl2.pc` (résoudre depuis le préfixe
candidat et le SDK ; utiliser `pkg-config --static`). Le chemin complet
de l'archive dans les métadonnées évite de sélectionner le SDL 2.0.9 du
SDK par accident. Pas de `SDL2main` moderne séparé : les applications
Orbis utilisent leur entrée `main`.

SDL2_image 2.8.12 (C/C++) et SDL2_mixer 2.8.2 (C) consomment désormais
le même fournisseur, explicitement via `SDL2_PREFIX` lors de la qualification. Le mixer réutilise par défaut la [fermeture Xiph active](integration.md#-audio-xiph-statique-hdr), 72 fichiers vérifiés par profil : pas de compilation
dupliquée des bibliothèques. Six liaisons Orbis D/R, anciennes archives
SDL2/SDL2main exclues et second build zéro travail. Deux témoins Debug
additionnels ont lié l'ancien SDL du SDK avant activation, donc
la compatibilité de l'existant reste disponible.

```bash
python3 -B toolchain/test-sdl2-consumers.py "$SDK" "$WORK/candidate" \
  "$XIPH_PROVIDER" "$IMAGE_ARCHIVE" "$MIXER_ARCHIVE" "$WORK"
```

Le préfixe Xiph ci-dessus est `ps4-kit-xiph/active` : profils
`debug/` et `release/`, cinq paquets et manifestes/identités chacun. SDL2_ttf 2.24.0 (minimum SDL 2.0.10) est également qualifié avec
FreeType 2.15.0 et HarfBuzz 15.2.0 riches, plus leurs dépendances
zlib/bzip2/libpng/Brotli déjà attestées. La [recette TTF](../toolchain/PS4KitTTF.cmake)
prépare uniquement SDL_ttf.c, SDL_ttf.h et LICENSE.txt (blobs officiels
`2a891473`, archive locale verrouillée). HarfBuzz est ON ; quatre
liaisons Orbis D/R C/C++ ont sélectionné les archives exactes et le
SDL2 moderne, sans recompilation de ces dépendances. Deuxième build
zéro travail. Témoin de rendu de texte à exécuter plus tard avec une
police autorisée ; aucune preuve matérielle.
Depuis #822, `SDL_TTF_ARCHIVE` suffit pour la fermeture SDL2 et polices
toutes actives : `PS4KitTTF.cmake` déduit FreeType/HarfBuzz, bzip2, PNG,
Brotli et zlib du SDK. La [preuve exacte](../toolchain/ttf-active-providers.json)
vérifie la paire, ses deux manifestes et les trois dépendances statiques,
ainsi que l'identité zlib et le profil. Le choix explicite
FREETYPE_PREFIX et ses racines complètes reste disponible ; un fragment
de sélection explicite est refusé. Quatre nouveaux ELF C/C++ D/R ont lié
les mêmes archives via le parcours automatique, second Ninja zéro ;
aucune bibliothèque reconstruite ni test PS4.


```bash
python3 -B toolchain/test-sdl2-ttf.py "$SDK" "$WORK/candidate" "$TTF_ARCHIVE" \
  "$FONTS_PROVIDER" "$BZIP2_PROVIDER" "$PNG_PROVIDER" "$BROTLI_PROVIDER" "$WORK"
```

La sélection CMake des recettes image/mixer/TTF reconnaît maintenant
le préfixe stable `ps4-kit-sdl2/active/debug` ou `release` sans option
supplémentaire ; un profil manquant ou une archive altérée est refusé.
`SDL2_PREFIX` permet une qualification explicite ; `SDL2_USE_LEGACY=ON`
permet de conserver volontairement le SDL 2.0.9 du SDK pour image/mixer
(et ne convient pas à TTF 2.24.0).

Le 31/12/2026, #808 (main `7efd542`, CI `52875312391` verte) a
permis la promotion par renommage sous garde disque, sans copie ni
mutation du SDK. Inventaire actif : 188 fichiers, 12 780 350 octets, SDK
identique. `ps4-kit info` vérifie les deux profils et génère leurs
arguments CMake/pkg-config ; dix liaisons Orbis D/R supplémentaires
(6 image/mixer + 4 TTF C/C++) ont réellement sélectionné le chemin
stable sans SDL2_PREFIX. Second build zéro travail pour chaque
consommateur, anciens SDL2/SDL2main exclus. Aucun candidat résiduel.
Les applications existantes qui lient explicitement l'ancien SDK
ne sont pas modifiées.

🎮 Les essais matériels restent dans la [grille permanente](a-tester.md#-sdl2-23210--fournisseur-actif).


## 🧭 Trouver un fournisseur

| Domaine | Fiches |
|---|---|
| Images et raster | [QOI](#-qoi-10--images-rgbrgba-sans-perte) · [JPEG XL](#-libjxl-0130-statique--jpeg-xl) · [SDL2_image](#-sdl2_image-facultatif) · [WebP 1.6.0 facultatif](#-webp-160-facultatif) · [libjpeg-turbo](#-libjpeg-turbo-statique-322--jpeg-et-turbojpeg-simd) · [WebP statique](#-webp-statique-160--image-animation-et-sharpyuv) · [LibTIFF](#-libtiff-statique-472--cc-codecs-et-bigtiff) · [libavif](#-libavif-statique-142--image-av1) · [LibRaw](#-libraw-statique-0223--photos-rawdng) · [LERC](#-lerc-statique-431--compression-raster-numérique) · [Little CMS](#-little-cms-statique-220-icc) |
| Polices et sous-titres | [FreeType](#-freetype-2150-facultatif) · [Fontconfig](#-fontconfig-statique-2182) · [libass](#-libass-statique-0175--rendu-ass-riche) · [libunibreak](#-libunibreak-statique-801--unicode-1700) · [FriBidi](#-fribidi-statique-1018--unicode-1800) |
| Métadonnées | [Exiv2](#-exiv2-statique-0289) · [TagLib](#-taglib-statique-232) |
| Compression et archives | [liblzma](#-liblzma-statique-xz-utils-585) · [Zstandard](#-zstandard-statique-160) · [bzip2](#-bzip2-statique-108) · [Brotli](#-brotli-statique-121-362) · [LZO](#-lzo-statique-210) · [Libdeflate](#-libdeflate-statique-127) · [LZ4](#-lz4-statique-1120) · [libarchive](#-libarchive-statique-3812-archives-en-lecture) · [libzip](#-libzip-1121--créer-et-modifier-des-archives-zip) · [LibMPQ](#-libmpq-092--archives) |
| Données SQL/XML/JSON/YAML/TOML/CBOR et configuration | [fast_float](#-fast_float-902--lecture-numérique-c) · [libcbor](#-libcbor-0152--sérialisation-binaire-cbor) · [toml++](#-toml-353--configuration-toml-header-only) · [LibYAML](#-libyaml-027-statique--analyse-et-émission-yaml) · [json-c](#-json-c-019-statique--json-en-c) · [Libconfig](#-libconfig-183-statique--configuration-c-et-c) · [SQLite](#-sqlite-statique-3550) · [Expat](#-expat-statique-2110) · [TinyXML2](#-tinyxml2-statique-1100) · [TinyXML legacy](#-tinyxml-legacy-statique-262) · [libplist](#-libplist-statique-291) · [nlohmann/json](#-nlohmannjson-3120-en-têtes-c) · [pugixml](#-pugixml-statique-116) · [libxml2](#-libxml2-statique-2154) · [libxslt](#-libxslt-statique-1145--exslt-0825) |
| Géométrie, SIMD et traitement d'images | [meshoptimizer](#-meshoptimizer-13--optimisation-de-maillages-3d) · [Earcut](#-earcut-325--triangulation-de-polygones) · [Highway](#-highway-140-statique--simd-jaguar) · [libyuv](#-libyuv-2000--conversion-et-mise-à-léchelle) |
| Codes matriciels | [qrcodegen](#-qrcodegen-180--génération-de-qr-codes) |
| Hachage non cryptographique | [xxHash](#-xxhash-084-statique--hachage-rapide) |
| C++ et texte | [fmt statique](#-fmt-statique-1221) · [spdlog](#-spdlog-statique-1170--fermeture-fmt-compilée) · [PCRE2](#-pcre2-statique-1050--unicode-sans-jit) · [fstrcmp](#-fstrcmp-statique-07d001) · [FlatBuffers](#-flatbuffers-261211--flatc-hôte-et-runtime-c-assortis) · [CrossGUID](#-crossguid-statique-023--uuid-v4) · [UtfCpp](#-utfcpp-421-header-only) · [utf8proc](#-utf8proc-2120--unicode-18) |
| Audio : compatibilité SRC | [Libsamplerate](#-libsamplerate-022-statique--conversion-de-fréquence) |
| Modules tracker | [Libmodplug](#-libmodplug-0892--décodage-de-modules-tracker) |
| Boucles d’événements | [Libevent](#-libevent-2113--boucle-dévénements) |
| Runtime Python | [CPython](#-cpython-statique-31411-338) |

Autres fournisseurs et contrats : [réseau](network-contract.md), [libnfs 5.0.2](network-contract.md#-libnfs-502--compatibilité-kodi-piers-660), [audio et GLM](integration.md), [vidéo et disques](video-codecs.md), [zlib du SDK](sdk-llvm22.md#-zlib-14--fournisseur-unique-du-sdk). Les versions et profils historiques restent dans chaque fiche, sans retag ni promotion automatique.

## 🔢 fast_float 9.0.2 · Lecture numérique C++

Fournisseur facultatif pour lire des nombres en C++ (entiers, float/double,
décimaux, notation scientifique et hexadécimale), indépendant du séparateur
de la locale. La bibliothèque amont est header-only et expose des erreurs
et un pointeur de fin ; le consommateur doit vérifier les deux si toute
l'entrée doit être un nombre. Pas de changement de libc++, de Kodi, ni de
runtime supplémentaire.

| Élément | Contrat |
|---|---|
| Source | [v9.0.2](https://github.com/fastfloat/fast_float/releases/tag/v9.0.2), commit `59cafef0c72a1d341484d89675eb97ef39efb370` |
| Licence | MIT OU Apache-2.0 OU BSL-1.0 ; les trois notices et crédits sont conservés |
| CMake | `find_package(FastFloat 9.0.2 EXACT CONFIG REQUIRED)`, `FastFloat::fast_float` |
| pkg-config | `fast-float = 9.0.2`, en-têtes seulement |

[Verrou source](../toolchain/fast-float.lock.json) : archive de commit
(184 696 octets, SHA-256 `29478fa10fcfadbba4e5a649d977287ff6a1a0f1f048fb8205c648df3fc93164`),
neuf en-têtes et cinq notices/crédits vérifiés par blob Git et SHA-256.
Commit non signé ; aucune fixture amont installée.

```bash
./ps4-kit source fast-float --archive "$ARCHIVE" --download
./ps4-kit port fast-float --archive "$ARCHIVE" --output "$CANDIDATE/common" --check-only
./ps4-kit port fast-float --archive "$ARCHIVE" --output "$CANDIDATE/common"
python3 -B toolchain/test-fast-float.py "$SDK" "$CANDIDATE/common"
```

Qualification sur SDK actif 368109b / LLVM 23.1.8 : deux exécutions hôte
C++17/20 avec ASan/UBSan, précision IEEE (arrondi pair, minimum subnormal,
maximum fini, zéro signé), dépassements numériques, chaîne partielle,
entier et caractères UTF-16 ; quatre liaisons Orbis Debug/Release C++17/20
avec structure OELF contrôlée. Pas de mesure de performance, couverture
exhaustive ou exécution PS4 revendiquée. Le paquet commun contient 20
fichiers (manifeste `c6649fad2a949249c4cbd4494c79505bb3a4f9bfe75cb348fdd87209d26c08cf`).
Promotion #789 (`f180e6b`, CI 52862887085) effectuée sous garde vers
`ps4-kit-fast-float/active/common` : 242 712 octets, 20 fichiers exacts,
aucun candidat ni rollback. Le consommateur créé par `ps4-kit new` utilise
les arguments CMake émis par `ps4-kit info` pour ce préfixe ; configuration et
liaison Debug réelles, OELF contrôlé, seconde compilation Ninja à zéro
travail. Aucun doublon par mode. L'inventaire global vérifie 59 familles /
122 paquets actifs, sans erreur.

## 📐 meshoptimizer 1.3 · Optimisation de maillages 3D

Bibliothèque C/C++ pour remapper les sommets, améliorer leur localité de
cache et compresser les indices et sommets (notamment glTF). Utile aux
applications 3D Orbis ; pas de nouvelle dépendance imposée à Kodi.

| Interface | Contrat |
|---|---|
| Archive | `lib/libmeshoptimizer.a`, `include/meshoptimizer.h` |
| pkg-config | `meshoptimizer = 1.3`, `-lmeshoptimizer -lc++ -lm` avec `--static` sur Orbis |
| CMake | `find_package(meshoptimizer 1.3 EXACT CONFIG REQUIRED)`, `meshoptimizer::meshoptimizer` |
| Profil | Statique PIC, CPU Jaguar `-march=btver2`, Debug/Release, témoin hôte |

[Version officielle v1.3](https://github.com/zeux/meshoptimizer/releases/tag/v1.3),
MIT, commit `9e1f07b159d3cb777f1c67ed31fc11fd117986f4`.
[Verrou](../toolchain/meshoptimizer.lock.json) : SHA-256 de l'archive
et 24 blobs officiels (sources C++, en-tête, CMake et notice) vérifiés.
Exclusion des exemples, modèles, outils gltfpack, JavaScript et dépendances
optionnelles. Les chemins de débogage de la recette sont remappés ; aucun
chemin de build temporaire dans les archives ni métadonnées.

```bash
./ps4-kit source meshoptimizer --archive "$ARCHIVE" --download
./ps4-kit port meshoptimizer --sdk "$SDK" --archive "$ARCHIVE" --output "$CANDIDATE"
```

🟢 **Qualification logicielle (#785).** Hôte C/C++17 : six sommets
originaux ramenés à quatre sans changer les deux triangles, réordonnancement
préservant les triangles, encodage/décodage bit à bit des sommets et de la
séquence d'indices, codec d'indices préservant les triangles orientés.
Quatre liaisons Orbis C/C++17 Debug/Release et deux liaisons supplémentaires
avec le pilote SDK et les flags pkg-config statiques ; tables dynamiques
et symboles liés contrôlés. Contrôle complémentaire de l'absence des
instructions hors Jaguar recherchées, sans garantie exhaustive du jeu
d'instructions. Aucun test matériel ni benchmark de rendu sur PS4.

| Mode | Fichiers | Octets | SHA-256 du manifeste |
|---|---:|---:|---|
| debug | 12 | 1305489 | `7678734cbada4cbbc89fc6de50afae7dcae032e91c41a690c14fd31c4525aeef` |
| release | 12 | 454365 | `e002dbeda8e115ef015b20484afe0790df7176856d9af30c6554927ab97253cc` |

[PR #786](https://github.com/Nabouna32/PS4-Kit/pull/786) fusionnée (`ca87607`, CI 52859267687).
Promotion sous garde vers `ps4-kit-meshoptimizer/active/{debug,release}` :
24 fichiers, 1 759 854 octets, manifestes exacts et aucun candidat restant.
`info --cmake-args` vérifié dans les deux profils ; un consommateur CMake
Debug réel lié depuis le préfixe actif, table dynamique contrôlée,
second Ninja sans travail. L'inventaire global vérifie 58 familles / 121
paquets actifs, sans erreur. Aucun besoin d'un SDK ou build Kodi supplémentaire.
Les fonctions testées ne constituent pas une qualification de tous les
codecs/maillages ou des entrées non validées ; l'application borne ses
entrées et ressources. Conserver la notice MIT à la redistribution.

## 📐 Earcut 3.2.5 · Triangulation de polygones

Transforme les contours 2D et leurs trous en indices de triangles pour
des maillages GLES/GLM (cartes, interfaces vectorielles, overlays).
Bibliothèque C++17 header-only, aucune dépendance ni archive binaire,
un seul paquet `common` pour tous les profils. Pas de modification Kodi.

| Interface | Contrat |
|---|---|
| Header | `include/mapbox/earcut.hpp` |
| pkg-config | `earcut = 3.2.5`, aucun flag de liaison |
| CMake | `find_package(earcut 3.2.5 EXACT CONFIG REQUIRED)`, `earcut::earcut` |
| Source | [v3.2.5 officiel](https://github.com/mapbox/earcut.hpp/releases/tag/v3.2.5), 17/12/2026, ISC |

[Verrou](../toolchain/earcut.lock.json) : commit
`90269656e5fddf8facd511d8bd6e77cbf2e492e7` non signé, identifiants
des blobs Git officiels et SHA-256 de l'archive contrôlés. Le seul
en-tête et la notice ISC originale sont installés ; aucun test ou
fichier de géométrie tiers embarqué.

```bash
./ps4-kit source earcut --archive "$ARCHIVE" --download
./ps4-kit port earcut --archive "$ARCHIVE" --output "$CANDIDATE/common"
```

🟢 **Qualification logicielle (#780).** Deux exécutions hôte ASan/UBSan
en C++17/20 : polygone concave (4 triangles, aire 7), carré avec trou
(8 triangles, aire 12), indices distincts valides, entrée vide.
Quatre liaisons Orbis C++17/20 Debug/Release et tables dynamiques
contrôlées, métadonnées relocalisables et inventaire common de 8 fichiers
(manifeste `5f3e6a0e154c349c576ae0bd46a9c0dc5e9a59ad2dd544e67479aaf52b8ec9de`).
Ne pas déduire une garantie pour tous les contours auto-intersectés,
données non fiables ou grandes géométries ; à l'application de borner
et valider les entrées. Aucun test matériel. [PR #781](https://github.com/Nabouna32/PS4-Kit/pull/781)
fusionnée, CI verte ; promotion sous garde vers `ps4-kit-earcut/active/common`
(8 fichiers, 52 777 octets). CMake Debug/Release pointe vers le même
paquet, sans duplication. Rejeu du port avec cache vérifié : inode et date
du header préservés.

## 🖼️ QOI 1.0 · Images RGB/RGBA sans perte

Petit format pour textures, icônes et images provenant des ressources
locales d'une application Orbis. Sans dépendance à une autre bibliothèque
de compression ou à FFmpeg. Aucune modification du support d'images de Kodi.

| Interface | Contrat |
|---|---|
| Archive | `lib/libqoi.a`, `qoi.h` et `ps4kit_qoi.h` |
| pkg-config | `qoi = 1.0.0`, `-lqoi` |
| CMake | `find_package(qoi 1.0.0 EXACT CONFIG REQUIRED)`, `qoi::qoi` |
| Profils | Debug / Release Orbis, témoin hôte |

Source [phoboslab/qoi](https://github.com/phoboslab/qoi), format 1.0.
Version de paquet Kit 1.0.0 (pas de tag/release amont) ; snapshot
`ffb2d2cb74a1de60819b21b939f7209aa53e91c1` du 27 septembre 2026,
non signé mais blobs Git officiels et SHA-256 de l'archive contrôlés.
[Verrou](../toolchain/qoi.lock.json), notice MIT originale conservée.
La référence est compilée telle quelle ; le Kit expose aussi une
surcouche mémoire stricte qui valide dimensions, canaux, terminaison,
longueur des opérations et nombre exact de pixels avant toute allocation
du décodeur. Le budget explicite porte sur les **octets pixels décodés**,
pas le tampon source ou le RSS global. Éviter le décodeur brut sur des
données non fiables : la référence peut accepter un flux épuisé.

```c
#include <ps4kit_qoi.h>
Ps4KitQoiImage image = ps4_kit_qoi_decode(blob, size, 4, max_decoded_bytes);
if (image.status == PS4_KIT_QOI_OK) {
    // Utiliser les pixels RGBA et les dimensions ; image possède le tampon.
    ps4_kit_qoi_release(&image);
}
```

🟢 **Qualification logicielle (#777).** Deux exécutions hôte C/C++ et un
témoin ASan/UBSan instrumentant le décodeur et le contrôle de structure :
image RGB indépendante, round-trip RGBA/RGB, refus de budget insuffisant,
opération tronquée, run trop long, flux excédentaire, terminaison et
signature invalides. Quatre liens Orbis D/R C/C++ et tables dynamiques
contrôlés, CMake/pkg-config relocalisés. Manifestes D/R `d3f6263d…` /
`237679c0…`. Aucun essai console ; une image décodée ne prouve pas son
rendu graphique. [PR #778](https://github.com/Nabouna32/PS4-Kit/pull/778)
fusionnée, CI verte. Profils promus sous garde vers
`ps4-kit-qoi/active/{debug,release}` (24 fichiers, 88 804 octets) sans
copie historique ; `ps4-kit info` vérifie les identités SDK, CMake Debug
et pkg-config Release.

## 📦 libcbor 0.15.2 · Sérialisation binaire CBOR

[Version officielle 0.15.2](https://github.com/PJK/libcbor/releases/tag/v0.15.2) (19 décembre 2026).
Format binaire compact pour échanger des données structurées entre applications C/C++, par exemple configurations ou états, sans dépendance réseau ou Kodi. Aucun remplacement du JSON de Kodi.

| Interface | Contrat |
|---|---|
| Archive | `lib/libcbor.a` et les en-têtes `cbor.h` / `cbor/` |
| pkg-config | `libcbor = 0.15.2`, `-lcbor` |
| CMake | `find_package(libcbor 0.15.2 EXACT CONFIG REQUIRED)`, `libcbor::libcbor` |
| Profils | Debug / Release Orbis, témoin hôte |

Le [verrou source](../toolchain/libcbor.lock.json) identifie le commit signé
`159421e`, son archive SHA-256 et les 50 fichiers nécessaires par SHA-256 et identifiant blob Git. Les sources sont MIT ; le module CMake JoinPaths est sous MIT ou CC0, choix MIT. Deux notices MIT conservées. La recette utilise la configuration CMake amont statique ; tests/exemples amont, sanitizers cibles et LTO désactivés. Croissance des buffers 2, pile de décodage 2048 et préallocation non vérifiée limitée à 16 éléments selon les paramètres amont. Ces paramètres ne constituent pas une limite mémoire globale : à l'application de borner la taille et la complexité des entrées non fiables et vérifier la consommation complète du message.

```bash
./ps4-kit source libcbor --archive "$ARCHIVE" --download
./ps4-kit port libcbor --sdk "$SDK" --archive "$ARCHIVE" --output "$CANDIDATE"
```

🟢 **Qualification logicielle (#770).** Clang 23.1.8 et SDK actif
(2 948 fichiers vérifiés) : deux exécutions hôte C/C++ (carte, copie,
sérialisation déterministe, tampon trop court, toutes troncatures, entrée
vide et dimension déclarée excessive rejetées) ; quatre consommateurs C/C++
Orbis D/R liés et tables dynamiques vérifiées. CMake/pkg-config relocalisés et
symboles `cbor_load`, `cbor_serialize` et `cbor_copy` attestés.
Manifestes D/R `930c6d1c…` / `e4f004a3…`. [PR #771](https://github.com/Nabouna32/PS4-Kit/pull/771) fusionnée, CI verte.
Les deux paquets (72 fichiers, 770 228 octets) sont promus sous garde vers
`ps4-kit-libcbor/active/{debug,release}` sans copie historique. `ps4-kit info
--provider libcbor` vérifie les inventaires, la version 0.15.2, les métadonnées
et l'identité SDK des deux profils. Aucune exécution sur PS4.

## 🌐 utf8proc 2.12.0 · Unicode 18

[Version officielle 2.12.0](https://github.com/JuliaStrings/utf8proc/releases/tag/v2.12.0),
bibliothèque C de normalisation NFC/NFD/NFKC, pliage de casse, validation UTF-8
et segmentation des graphèmes. Complément de l'encodage UtfCpp et des limites
de lignes de libunibreak ; pas de remplacement imposé à Kodi ni changement
des règles des noms de fichiers du système. Les transformations Unicode ne
constituent pas à elles seules une politique d'identité ou de sécurité.

| Interface | Sélection |
|---|---|
| Archive | `lib/libutf8proc.a`, `include/utf8proc.h` |
| pkg-config | `libutf8proc = 2.12.0`, `-lutf8proc`, `-DUTF8PROC_STATIC` |
| CMake | `find_package(utf8proc 2.12.0 EXACT CONFIG REQUIRED)`, `utf8proc::utf8proc` |

[Verrou source](../toolchain/utf8proc.lock.json) : commit
`79cdd5ab40c79afa559f689ffc13b76812dee1ac` (signature vérifiée par GitHub),
archive 208 097 octets, SHA-256
`e8fadfcd531d65525cbef157b866c5408e2e3f0d7c0f3aefb0bce01a7a08e35d`.
Les 53 blobs de l'arbre officiel ont été comparés à l'archive, huit fichiers
nécessaires sont verrouillés. Notice MIT et licence des données Unicode
telle que distribuée par l'amont (copyright 1991–2007) incluse dans
`share/licenses/utf8proc/LICENSE.md`. Le tableau Unicode n'est pas modifié.

La [recette](../toolchain/build-utf8proc.sh) utilise le CMake statique amont
hors arborescence, sans téléchargement des tests Unicode pendant la
compilation. Le PC amont expose des chemins absolus et une définition
d'export ; seul le PC installé est remplacé par le [contrat statique
relocalisable](../toolchain/libutf8proc.pc), cohérent avec la cible CMake amont.

```bash
./ps4-kit port utf8proc --sdk "$SDK" --archive "$UTF8PROC_ARCHIVE" --output "$CANDIDAT"
```

🟢 **Qualification logicielle (#756)** : hôte Clang 23.1.8, exécution
C/C++ des témoins : Unicode 18, NFC/NFD, casse de Straße, NUL explicite,
CHARBOUND+COMPOSE et +DECOMPOSE, refus UTF-8 invalide, graphèmes et
libération avec `utf8proc_free`. Les deux consommateurs Orbis Debug et
Release lient réellement les symboles map/free/grapheme et leurs tables
dynamiques sont cohérentes. CMake/pkg-config vérifiés dans les trois modes.
SDK actif 368109b, aucune modification du sysroot.

| Profil | Taille archive | SHA-256 manifeste |
|---|---:|---|
| Debug | 386 388 octets | `988c72c101d14ec6c8e5677bdb149ff19724adab1f5acf8e7d2287b91ae8a1ed` |
| Release | 361 164 octets | `cad9bcbf68b48897753a25f75996533a8f725a8e387bd0af68efcda426e8b66f` |

⚪ Exécution PS4 non effectuée ; le [témoin](../toolchain/test-utf8proc.c)
reste disponible pour une application de qualification autorisée.
🟢 **Fournisseur actif et consommé (#757).** Les 24 fichiers du candidat
exact ont été promus après fusion et CI sous garde volume, vers
`ps4-kit-utf8proc/active/{debug,release}` (851 930 octets logiques,
aucun rollback ni candidat résiduel). Les deux identités SDK correspondent.
Les commandes `info --provider utf8proc --pkg-config-args` et
`--cmake-args` désignent réellement ce fournisseur. Deux applications C
temporaires liées à l'archive active (carte de liaison, dynamique cohérente)
produisent 1 163 952 octets en Debug et 1 125 320 en Release ; seconde
compilation Ninja sans travail dans les deux profils. `info --all-providers`
vérifie 50 familles / 103 paquets actifs, aucune erreur. Aucun consommateur
Kodi modifié et aucune exécution réelle sur PS4.

## 📱 qrcodegen 1.8.0 · génération de QR codes

[Fournisseur officiel Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library),
[dernière release 1.8.0](https://github.com/nayuki/QR-Code-generator/releases/tag/v1.8.0),
MIT : générer des matrices QR à partir de texte ou d'octets, par exemple
un lien d'aide, un code d'appairage ou des données locales. L'API C est
utilisable en C++ par le même en-tête, sans allocation dynamique ; les
deux buffers sont fournis par l'application (maximum
`qrcodegen_BUFFER_LEN_MAX`). Versions 1 à 40, quatre niveaux ECC,
masque explicite ou automatique ; aucun décodeur, caméra, affichage,
connexion réseau ni extension Kodi imposée.

| Accès | Sélection |
|---|---|
| Bibliothèque | `lib/libqrcodegen.a`, `include/qrcodegen.h` |
| pkg-config | `qrcodegen = 1.8.0`, `-lqrcodegen` |
| CMake | `find_package(qrcodegen 1.8.0 EXACT CONFIG REQUIRED)`, `qrcodegen::qrcodegen` |

[Verrou source](../toolchain/qrcodegen.lock.json) : commit
720f62b, archive codeload 193 400 octets SHA-256
d80795686f3e58448c7b76830bb5c40847b7eaae1996c28f0422a029b66c2bb0,
tag annoté non signé selon l’API ; deux blobs C, notice MIT du README et
référence Python vérifiés par SHA-256 et identifiant Git. Arbre officiel
de 73 entrées, aucune fixture musicale ; aucun demo ni générateur
externe compilé ou livré. La [recette](../toolchain/build-qrcodegen.sh)
extrait uniquement les sources attestées, le fournisseur est statique
et relocalisable. La notice amont reste incluse dans l'en-tête
et dans le dossier share/licenses/qrcodegen.

~~~bash
./ps4-kit port qrcodegen --sdk "$SDK" --archive "$QRCODEGEN_ARCHIVE" --output "$CANDIDAT"
~~~

🟢 Qualification logicielle H/D/R : [témoin C/C++](../toolchain/test-qrcodegen.c)
exécuté sur hôte, deux liens Orbis par profil et tables ELF vérifiées.
Cinq matrices originales (texte, URL fictive, binaire avec zéro,
numérique, 2 953 octets en version 40) identiques au témoin Python
officiel ; 2 954 octets en version 40 et texte trop long en version 1
refusés. Les symboles de génération et restitution sont réellement liés,
aucun import malloc/calloc/realloc/free dans l'archive C. CMake et
pkg-config relocalisés. Manifestes D
`8e5d15fd985778d48ec67d19c5dc40ee3cbccc39397910ff52409ab97a24e90b`
et R
`216cfddd12cebc60e9db5119d7141b1f9e2cfd08cb89b265f8f12f53141d0855`
sur SDK 368109b. Promotion atomique de 22 fichiers après fusion de
#753 (CI verte) sous `ps4-kit-qrcodegen/active/{debug,release}`,
sans ancien préfixe ni copie candidate restante. Nouveau témoin C lié
via les drapeaux pkg-config actifs, export CMake exact, tables ELF
cohérentes : Debug 824 696 octets, Release 781 328 octets. L'identité
SDK correspond exactement (49 familles/101 paquets actifs vérifiés,
zéro erreur). Aucun OELF, empaquetage ou exécution matérielle.

Exemple : obtenir la commande qui fournit les options de compilation
et de liaison à un projet C/C++ indépendant :

~~~bash
./ps4-kit info "$SDK" --provider qrcodegen --pkg-config-args debug
# Ajouter --cflags --libs qrcodegen à la commande affichée.
~~~

L'application fournit les buffers de l'API C puis utilise
qrcodegen_getSize/qrcodegen_getModule pour son propre affichage.
Le [témoin](../toolchain/test-qrcodegen.c) donne cinq exemples originaux
sans secret ou donnée utilisateur.

## 🗂️ toml++ 3.5.3 · configuration TOML header-only

[Release officielle MIT](https://github.com/marzer/tomlplusplus/releases/tag/v3.5.3)
du 29/12/2026, [verrou source](../toolchain/tomlplusplus.lock.json) et
[notice exacte](../toolchain/tomlplusplus.LICENSE). L'en-tête unique
`toml.hpp` possède le digest SHA-256 officiel de l'asset et le blob Git
identique au commit e2d7b895. Aucun autre fichier de source amont, test ou
bibliothèque binaire n'est nécessaire. Conserver la notice MIT à la redistribution.

| Accès | Sélection |
|---|---|
| CMake | `find_package(tomlplusplus 3.5.3 EXACT CONFIG REQUIRED)`, `tomlplusplus::tomlplusplus` |
| En-tête | `#include <toml++/toml.hpp>` (C++17 minimum) |
| pkg-config | `pkg-config --cflags tomlplusplus`, aucun flag de liaison |

`./ps4-kit port tomlplusplus --archive "$TOML_HEADER" --output "$FAMILY/candidate/common"`
prépare **un seul** paquet commun (8 fichiers) pour les deux profils.
La [qualification](../toolchain/test-tomlplusplus.py) utilise ce même
préfixe, hôte C++17/20 ASan/UBSan, lecture de tables et tableaux, sérialisation/
relecture et entrée dupliquée refusée. Quatre liaisons Orbis Debug/Release
C++17/20 passent avec LLVM 23.1.8 et SDK 368109b : 3 131 392 / 3 170 392
octets en Debug et 1 862 104 / 1 862 224 en Release. Aucune exécution cible.
Manifeste commun SHA-256 `1292e1872dc8b5d1dd09d535775abb44c30d9006bf37d02507feea23719819dd`,
pkg-config relocalisé et rejeu d'installation sans écriture validés.
Aucun SDK, bibliothèque compilée ou dépendance Kodi supplémentaire.

## 🧮 xxHash 0.8.4 statique · hachage rapide

Fournisseur facultatif [#696](https://github.com/Nabouna32/PS4-Kit/issues/696),
[release officielle](https://github.com/Cyan4973/xxHash/releases/tag/v0.8.4)
et [verrou source](../toolchain/xxhash.lock.json). Licence BSD-2-Clause
de la bibliothèque ; l’exécutable xxhsum et les tests amont ne sont pas
livrés. Les 100 blobs source comparés au commit officiel sont conformes,
dont cinq fichiers .bat convertis CRLF suivant .gitattributes.
Hachage XXH32, XXH64 et XXH3 (64/128 bits) destiné aux ressources et
caches : **ne pas l'utiliser comme primitive cryptographique**.

| Accès | Sélection |
|---|---|
| CMake | `find_package(xxHash 0.8.4 EXACT CONFIG REQUIRED)` et `xxHash::xxhash` |
| pkg-config | `pkg-config --static --cflags --libs libxxhash` |

La recette compile seulement xxhash.c, sans dispatch x86 dynamique ni
CLI, selon les capacités de compilation du Kit. Qualification :
`./ps4-kit port xxhash --sdk "$SDK" --archive "$XXHASH_ARCHIVE" --output "$CANDIDATE"`.
🟢 LLVM 23.1.8, SDK 368109b : vecteurs connus XXH32/64 et XXH3, lecture
d’entrée non alignée, hachage progressif multibloc, réinitialisation d’état et
conversion canonique 128 bits en C/C++ hôte ; relecture des manifestes,
CMake/pkg-config relocalisés et quatre liaisons Orbis D/R. Archive composée
du seul objet xxhash.c (suffixe .o hôte/.obj Orbis), aucune bibliothèque
partagée ni exécutable. 13 fichiers par profil.

| Profil | SHA-256 manifeste |
|---|---|
| Debug | `4408621852244cdeeb575a23ff3ce6fe742ddb8736bf5f386e08025783acdc1a` |
| Release | `d8f98428ec2b0098547b0120bad46263e31ce010db8b1f2b2c71071e5c6563e2` |

⚪ Exécution et performance sur PS4 non mesurées. Aucun remplacement
du sysroot ni changement nécessaire pour Kodi.

## ⚡ Highway 1.4.0 statique · SIMD Jaguar

Fournisseur facultatif [#714](https://github.com/Nabouna32/PS4-Kit/issues/714),
[release officielle 1.4.0](https://github.com/google/highway/releases/tag/1.4.0)
et [verrou source](../toolchain/highway.lock.json). Licence au choix Apache-2.0
ou BSD-3-Clause pour le cœur ; contrib non construit. Archive officielle
3 691 557 octets, SHA GitHub exact, licence originale vérifiée. Le masque
static SSE4 (128 bits) est propagé aux consommateurs CMake et pkg-config :
pas de dispatch AVX2/AVX-512 sur Jaguar. Clang -march=btver2 est le profil
matériel du Kit ; il inclut les instructions SSE4, AES et PCLMUL requises
par ce backend Highway. Le choix reste explicite, sans prétendre à une
mesure de performance réelle.

| Accès | Sélection |
|---|---|
| CMake | find_package(hwy 1.4.0 EXACT CONFIG REQUIRED), hwy::hwy |
| pkg-config | libhwy, HWY_COMPILE_ONLY_STATIC=1, HWY_BASELINE_TARGETS=HWY_SSE4 |
| Recette | ps4-kit port highway --sdk "$SDK" --archive "$HWY_ARCHIVE" --output "$CANDIDATE" |

🟢 LLVM 23.1.8 et SDK 368109b : port statique cœur uniquement, aucun
hwy_test, outil ou bibliothèque partagée livré. Le témoin C++17 et C++20
exécuté sur hôte additionne 71 octets non alignés avec saturation, vérifie
chaque valeur, les sentinelles et le dernier bloc partiel. Les quatre liens
Orbis Debug/Release, les manifestes et les métadonnées relocalisables sont
vérifiés. Le témoin contient l'instruction d'addition saturée SIMD ;
le masque statique et un contrôle complémentaire de symboles/mnémoniques
refusent les familles plus récentes identifiées. Ce contrôle n'est pas une
preuve exhaustive de l'ISA ni un essai console.

| Profil | SHA-256 manifeste |
|---|---|
| Debug | 08e4fac8d2f552206b7155c4e8eb27e5959908276d73068f6a94b4459d57f178 |
| Release | ff6ac9b41d9c7c1d42b7ca9eee16cf03c6d09afdfbfe80a5a23df755c8ef26c1 |

48 fichiers par profil (96 et 9 579 512 octets au total), archive Debug
1 522 474 octets, Release 95 688. Highway est un prérequis possible de
JPEG XL ; la compatibilité libjxl 0.13.0 et son intégration FFmpeg/Kodi
restent à qualifier indépendamment. Aucun SDK de base modifié,
aucune exécution PS4 revendiquée.

## 🎨 libyuv 2000 · conversion et mise à l'échelle

Fournisseur facultatif de conversion de plans YUV et RGB, rotation et mise à
l'échelle. [Source officielle](https://chromium.googlesource.com/libyuv/libyuv/+/3cd1e08fbb06dba5658f0d69a56eddbaddcbf627),
[verrou](../toolchain/libyuv.lock.json) au commit `3cd1e08` (version amont 2000).
Licence BSD-3-Clause et notice PATENTS conservées. Pas de décodage vidéo
ni d'accélération matérielle : calcul logiciel, utile à la manipulation
des pixels NV12/P010, caméra, rendu ou capture d'applications génériques.
Kodi conserve son moteur FFmpeg/swscale ; aucune deuxième chaîne intégrée.

| Contrat | Valeur |
|---|---|
| Bibliothèque | `lib/libyuv.a`, en-têtes `include/libyuv.h` |
| pkg-config | `libyuv = 2000`, `-lyuv` |
| CMake | `find_package(libyuv 2000 EXACT CONFIG REQUIRED)`, `libyuv::yuv` |
| Profil | Statique, conversion/rotation/scale, JPEG non activé |

```bash
./ps4-kit port libyuv --sdk "$SDK" --archive "$LIBYUV_ARCHIVE" --output "$CANDIDATE"
```

Le patch [static-only](../toolchain/libyuv-2000-static-only.patch) rend
optionnels shared/CLI : sur Orbis, le suffixe statique et partagé génère
sinon deux règles Ninja pour le même fichier. CMake amont garde son défaut ;
aucune modification des algorithmes. Le CPU de base est Jaguar, les variantes
x86 amont choisissent leurs chemins par CPUID/XCR0. Ne pas forcer de drapeau
CPU non détecté. JPEG reste hors du profil (pas de fermeture implicite).

🟢 Qualification du 2026-12-30 20:42 (Paris), LLVM 23.1.8 et SDK 368109bd :
3 exécutions hôte (C11/C++17/C++20), six liens cibles puis inspection OELF
D/R avec CREATE_FSELF explicite. Mire synthétique 37×9, aller-retour I420/NV12
et P010→NV12 exacts, alpha ARGB, écart scalaire/SSE ≤1, réduction point exacte,
box à 1 LSB maximum (réciproque fixe), rotation exacte et largeur nulle
refusée. Vérification des symboles SSE, masque Jaguar observé 0x0f09 sur l'hôte (contrôle séparé) et absence de dépendance JPEG.
Manifests : Debug `03582ddb9dcf7a0b21b299ca8c7e8ae030aaa7021c99d5f057d5567f03541fd7`,
Release `b4e780d343c38fa53ffdc4136fb51821cbbfbfa5c403ddfe4397500fe48a44d0`.
Les exports du Kit ne changent pas ; la [grille PS4](a-tester.md) distingue
le fonctionnement matériel encore inconnu. Fournir CREATE_FSELF si
l'inspection OELF doit être reproduite par le CLI, sinon seul le lien
est attesté. Aucun PKG ni console.

🟢 Promotion #734 après fusion #733 (main d76fff4), le 2026-12-30 20:44 :
`ps4-kit-libyuv/active/{debug,release}`, 68 fichiers, 6 647 676
octets logiques ; aucun candidat résiduel. Les deux manifestes et
leurs membres ont été revérifiés après déplacement, `./ps4-kit info "$SDK" --provider libyuv`
retrouve la version 2000, le SDK identique, la cible CMake et le
pkg-config par profil. Seule la zone temporaire de diagnostic hôte
de cette session a été supprimée (19 456 000 octets alloués), archive
source intacte. Aucune modification du SDK ou de Kodi.

## 🖼️ libjxl 0.13.0 statique · JPEG XL

Fournisseur facultatif [#716](https://github.com/Nabouna32/PS4-Kit/issues/716),
[release officielle v0.13.0](https://github.com/libjxl/libjxl/releases/tag/v0.13.0),
[verrou source et fermeture](../toolchain/libjxl.lock.json).
Source officielle 5a7da834 : 878 blobs comparés, 866 fichiers réguliers et
12 liens de scripts de benchmark ; aucun sous-module ni fixture testdata
téléchargé. BSD-3-Clause, notice PATENTS et AUTHORS conservés. Le cœur
est construit avec encodeur, décodeur, reconstruction JPEG, boxes,
gestion des couleurs LCMS2 et bibliothèque de threads ; outils, tests
amont, benchmarks, plugins, JPEGli/SJPEG optionnel et dépendances
embarquées ne sont pas livrés.

Le port consomme réellement Highway 1.4.0 SSE4, Brotli 1.2.1 et LCMS2 2.20
du Kit, manifestes D/R exacts consignés dans le verrou. Le correctif
FindLCMS2 utilise le vrai nom pkg-config et sa version, sans déduire une
version incorrecte du header. Les métadonnées pkg-config sont
relocalisables et expriment les versions exactes des fournisseurs.
Les 149 commandes C++ de chaque profil propagent le masque statique
Jaguar. Debug optimisé -O1 -g, Release -O2 ; le seuil de pile SDK
5632 octets reste une erreur de compilation dans les deux profils.
La première construction Debug non optimisée avait signalé un cadre
SIMD de 8744 octets ; la correction est l'optimisation, pas le masquage
du diagnostic.

| Accès | Sélection |
|---|---|
| Bibliothèques Kit | libjxl.a, libjxl_cms.a, libjxl_threads.a |
| pkg-config statique | libjxl = 0.13.0, libjxl_threads = 0.13.0 |
| Recette | toolchain/build-libjxl.sh MODE SDK ARCHIVE OUT HWY BROTLI LCMS2 |
| Témoin | toolchain/qualify-libjxl-consumer.py MODE SDK PREFIX HWY BROTLI LCMS2 WORK |

Pour les profils cibles, fournir les chemins actifs correspondants
du Kit (par exemple ps4-kit-highway/active/debug). Les chemins hôte
sont des constructions de qualification temporaires avec les mêmes
versions et les recettes build-highway.sh, build-brotli.sh,
build-lcms2.sh puis package-lcms2.sh. Exécuter via le garde
scripts/disk_guard.py --kit-build --dest FAMILY --peak-bytes 3000000000.
En cas de correction des seuls drapeaux de compilation, la recette reprend
le même workspace d'identité source et dépendances inchangée.

La recette contrôle le SDK courant, pas l'identité historique 368109b.
Elle vérifie les versions, profils et inventaires effectifs de Highway,
Brotli et LCMS2, inscrit leur fermeture exacte dans le paquet, et
atteste le SHA du SDK réellement utilisé avant/après construction.
Le témoin reprend l'origine attestée du paquet, et relie avec le SDK
actif lorsque ses entrées statiques sont inchangées.

🟢 01/01/2027 : avec SDK 6d93aeb (manifeste 516fe3a2), les fournisseurs
JXL actifs D/R sont conservés sans reconstruction et les deux ELF
témoins sont liés (SHA a286d557 et b04224cc). Deux nouvelles constructions
isolées D/R avec la même archive source vérifiée (aucun téléchargement)
et la fermeture active ont également passé : manifestes c5bcfdbb et
6c56a459, marqueur SDK exact 516fe3a2 ; inventaires actifs inchangés.
Aucun test matériel.

🟢 LLVM 23.1.8 et SDK 368109b : une image RGB originale de 19×11
(627 octets) encodée sans perte en 238 octets, pixels décodés exactement
sur hôte et flux tronqué refusé ; runner deux threads effectivement
utilisé. Liaisons Orbis D/R réussies avant et après déplacement du
préfixe, symboles encodeur, décodeur, runner et SSE4 présents. Aucun
symbole de cible AVX2/AVX3 détecté dans le témoin. 37 fichiers par profil.

| Profil | SHA-256 manifeste |
|---|---|
| Debug | 0bad108270b9925b0b9daccb34f1f47673d13c23c42adc57b4e5239443a5b61a |
| Release | 7a6d497a5a1248db925218e73bc61d9f9a60cfae681d13eefe922fd72763230a |

ELF relocalisés : Debug 43 005 168 octets,
SHA-256 2edc135d4b9c879d758cf76ff514cc9628c88b4399f4f7c5bb66ae8b4d9b6418 ;
Release 4 843 944 octets,
SHA-256 445e287f5e656d4ae01306d0a042f3e8baf42acd738d6c514fe60dc7097a0bfa.
Les deux paquets totalisent 110 031 354 octets.

⚪ Aucun test réel PS4. Kodi Piers au relevé de 53c3a121 ne déclare
ni extension .jxl ni type MIME image/jxl dans son lecteur d'images ;
le fournisseur est générique, pas une fonctionnalité Kodi livrée.
La qualification éventuelle d'une fermeture FFmpeg/JPEG XL et sa
sélection par Kodi restent distinctes du portage fidèle.

## 📄 LibYAML 0.2.7 statique · analyse et émission YAML

Fournisseur facultatif [#688](https://github.com/Nabouna32/PS4-Kit/issues/688), MIT, [version officielle 0.2.7](https://github.com/yaml/libyaml/releases/tag/0.2.7). La version 0.2.6 corrige CVE-2026-44842 (limite de profondeur), 0.2.7 corrige les métadonnées ABI libtool. Le tarball de distribution officiel ne comporte pas les deux fichiers de configuration CMake nécessaires ; les 70 blobs du tarball source du tag 1ebd83d correspondent exactement à son arbre Git. [Verrou](../toolchain/libyaml.lock.json), aucun patch Orbis ni dépendance externe.

| Accès | Sélection |
|---|---|
| CMake | find_package(yaml 0.2.7 EXACT CONFIG REQUIRED), cible yaml |
| pkg-config | pkg-config --static --cflags --libs yaml-0.1 |

La [recette](../toolchain/build-libyaml.sh) utilise le projet CMake natif statique, sans tests amont installés. Le fichier pkg-config provient du modèle officiel et reste relocalisable. L'API globale de limite de profondeur est conservée ; ne pas augmenter cette limite pour traiter des données non fiables.

### 🧪 Qualification

Sur SDK 368109b et LLVM 23.1.8 : analyse/émission aller-retour d'un document original simple, rejet de syntaxe invalide, limite par défaut de 1 000 niveaux et limite réduite vérifiées sur hôte C/C++. Liaison Orbis D/R C/C++ et relocation CMake/pkg-config réussies. Le profil hôte temporaire est retiré ; aucun accès matériel ni bibliothèque de Kodi modifiée.

| Profil candidat | SHA-256 du manifeste |
|---|---|
| Debug | 0e3deffd12c86824c6dbbe9d3e6b75f453d7f96b6e5bd80a7a592beeab6c5b28 |
| Release | 8dc02df3a6c07f9a13744369f7a302c2c518b72e60d1dd5e9d8eb200a85dff9b |

24 fichiers au total dans les deux profils, aucune archive hôte persistante. Exécution PS4 ⚪.

## 🎛️ Libsamplerate 0.2.2 statique · conversion de fréquence

Fournisseur facultatif [#679](https://github.com/Nabouna32/PS4-Kit/issues/679) : API C SRC de [Libsamplerate 0.2.2](https://github.com/libsndfile/libsamplerate/releases/tag/0.2.2), BSD-2-Clause, [verrou](../toolchain/libsamplerate.lock.json). L’arbre Git de publication confirme les 96 fichiers exportés, avec la normalisation CRLF du fichier Windows et les exclusions .git prescrites par .gitattributes. Deux corrections CMake officielles sont reprises à empreinte verrouillée. Aucun fichier musical externe, exemple audio ni dépendance libsndfile ; les cinq convertisseurs amont sont conservés. Le choix SoXR/FFmpeg de Kodi ne change pas.

| Accès | Sélection |
|---|---|
| CMake | `find_package(SampleRate 0.2.2 EXACT CONFIG REQUIRED)` ; `SampleRate::samplerate` |
| pkg-config | `pkg-config --static --cflags --libs samplerate` |

### 🧪 Qualification

La [recette](../toolchain/build-libsamplerate.sh) conserve le chemin de clipping logiciel prévu par le projet pour la compilation croisée, au lieu de supposer le comportement CPU. La [qualification](../toolchain/qualify-libsamplerate.py) utilise l’orchestrateur H/D/R déjà partagé avec Libconfig et json-c. Les tests hôte C/C++ utilisent uniquement 1 024 valeurs numériques constantes (aucun son joué) pour les cinq modes. Ratio 1,5 : 1 536 trames dans quatre modes, 1 537 dans ZOH ; le mode linéaire consomme 1 023 trames, les autres 1 024. Valeurs finies, amplitude intérieure et refus de ratio nul contrôlés. Relocation CMake/pkg-config et liens Orbis D/R : 🟢. Exécution cible et performance réelle : ⚪.

| Profil candidat | SHA-256 du manifeste |
|---|---|
| Debug | `6a4ccc8637ad402d952a38df82c6a036435de9591a31608ec926e8968214b3ba` |
| Release | `1e2dc6cadff3b7eafcf6fb7311393f1297bd7a43be372c672e2fe6adc414ca17` |

SDK de qualification 34ef602, LLVM 23.1.8. Ne pas confondre soumission AudioOut, resampling, qualité perçue ou support des formats de fichiers. Le profil hôte ne reste pas stocké après la qualification.

## 📄 json-c 0.19 statique · JSON en C

Fournisseur facultatif [#675](https://github.com/Nabouna32/PS4-Kit/issues/675), [source officielle sans documentation](https://github.com/json-c/json-c/releases/tag/json-c-0.19-20260627) et empreinte de publication consignées dans [le verrou](../toolchain/json-c.lock.json). Licence MIT. Le Kit expose aussi nlohmann/json pour C++, mais il n'est pas un substitut à l'API C json-c. Aucun changement de fournisseur Kodi ni du SDK de base.

| Accès | Sélection |
|---|---|
| CMake | `find_package(json-c 0.19 EXACT CONFIG REQUIRED)` et `json-c::json-c` |
| pkg-config | `pkg-config --static --cflags --libs json-c` |

La [recette](../toolchain/build-json-c.sh) rétablit les sondes de symboles CMake normalement omises pour une cible Generic : math et snprintf sont réellement contrôlés, pas forcés. Le profil cible exige `getrandom` du Kit. RDRAND et bibliothèques hôtes supplémentaires restent désactivés ; support de threading partiel amont activé (pas de promesse de sécurité d'accès concurrent à un objet partagé). Le germe de table de hachage **n'est pas un générateur de secrets** : l'amont peut se rabattre sur le temps si l'entropie système échoue ; Orbis signale explicitement ce repli, sans modifier l'API. Aucune affirmation d'entropie ou locale réellement testée sur PS4.

### 🧪 Qualification

La commande [qualify-json-c.py](../toolchain/qualify-json-c.py) utilise le même [orchestrateur H/D/R](../toolchain/qualify-static-provider.py) que Libconfig ; pas de duplication des builds hôte ni de la procédure de relocation. Sous garde :

```bash
python3 -B scripts/disk_guard.py --kit-build --dest "$(dirname "$CANDIDATE")" \
  --peak-bytes 1000000000 -- python3 -B toolchain/qualify-json-c.py \
  "$SDK" "$JSON_C_ARCHIVE" "$CANDIDATE"
```

🟢 LLVM 23.1.8, SDK 34ef602 : tests hôte C/C++ (parseur strict, pointeur JSON, entier 64 bits, référence/libération et entrée invalide), contrôle des manifestes après déplacement, CMake/pkg-config et quatre liaisons Orbis D/R. Profil hôte temporaire supprimé. ⚪ Exécution PS4 non effectuée.

| Profil candidat | SHA-256 du manifeste |
|---|---|
| Debug | `dd01ec95d182cd6d7bd400cc82de00e758f7f8b7c3b1c609ff346afcce2ef1cc` |
| Release | `ef6b6ee74135923291b5731619b5df785b9d7861d325c8dffc76dd313cf1fa1e` |

## ⚙️ Libconfig 1.8.3 statique · configuration C et C++

Fournisseur facultatif [#673](https://github.com/Nabouna32/PS4-Kit/issues/673), version officielle [v1.8.3](https://github.com/hyperrealm/libconfig/releases/tag/v1.8.3) et [verrou source](../toolchain/libconfig.lock.json). Les 268 blobs ont été comparés à l'arbre Git exact. LGPL-2.1-or-later ; notices et patch inclus. En cas de redistribution statique, respecter notamment les obligations de fourniture du code correspondant et de possibilité de reliaison.

Le [patch de construction](../toolchain/libconfig-1.8.3-single-core.patch) conserve une seule archive C `libconfig.a` ; l'archive `libconfig++.a` contient uniquement l'interface C++ et dépend du moteur C. Aucun exemple, fuzzing, outil installé, bibliothèque partagée ni modification du sysroot actif.

| Accès | Sélection |
|---|---|
| CMake | `find_package(libconfig 1.8.3 EXACT CONFIG REQUIRED)` ; `libconfig::config` ou `libconfig::config++` |
| pkg-config | `pkg-config --static --cflags --libs libconfig` ou `libconfig++` |

### 🧪 Qualification

```bash
./ps4-kit info "$SDK"
python3 -B scripts/disk_guard.py --kit-build --dest "$(dirname "$CANDIDATE")" \
  --peak-bytes 1000000000 -- python3 -B toolchain/qualify-libconfig.py \
  "$SDK" "$LIBCONFIG_ARCHIVE" "$CANDIDATE"
```

Sous LLVM 23.1.8 et SDK 34ef602 : hôte C/C++ (lecture hiérarchique, entrée absente, syntaxe invalide), vérification des manifestes après déplacement, CMake et pkg-config relocalisés et liaisons Orbis D/R réussies. Aucun test réel de locale, filesystem ou exécution PS4.

| Profil candidat | SHA-256 du manifeste |
|---|---|
| Debug | `29ab0c18139a0b415793d85d964c494153fb13a2ab5d91de24b1b2171c5c8e71` |
| Release | `7029b898dff9dada9e56dc5298c9b0f96095f0028796ed25a037a6048919e826` |

Les deux paquets sont indépendants du SDK de base. Le profil hôte ne reste pas stocké après la qualification ; le contrat d'export n'est pas modifié. Ne pas initialiser automatiquement une configuration ni masquer une erreur de lecture dans le consommateur.

## 🔁 Préfixes fournisseurs actifs

Sur le poste de référence, un fournisseur versionné est exposé sous
`~/dev/toolchains/ps4-kit-<famille>/active/<profil>` (sous-paquets
éventuels pour une fermeture telle que FreeType/HarfBuzz). Un profil
`common` est réservé aux paquets d'en-têtes textuels non exécutables :
un seul manifeste, aucun mélange avec Debug/Release/Host, aucun binaire,
profil ` header-only ` explicite. Le paquet n'atteste pas une identité
SDK spécifique tant qu'il n'enregistre pas de marqueur ; les liaisons
de consommateurs restent les preuves. Les recettes
et verrous conservent les versions et empreintes ; une autre version
seulement lorsqu'un consommateur l'exige reste explicitement distincte,
sans dupliquer le SDK entier. Le profil hôte historique n'est pas
remplacé implicitement par Debug/Release.

Pour introduire le chemin actif d'un fournisseur historique déjà attesté,
sans reconstruction, utiliser scripts/promote-provider-layout.py avec
--family, --source-build (commit de fabrication d'origine), et un
--incoming MANIFEST=SHA256 par profil. Sans --apply, le plan vérifie
l'inventaire complet de la source, son volume et l'absence de candidat
ou d'actif. Avec --apply, le garde disque, main fusionné propre et
l'ascendance du commit de fabrication sont requis. Une fabrication sur
une branche fusionnée en squash est acceptée avec --merged-pr NUMÉRO
uniquement si le commit source est ancêtre de la tête de cette PR
fusionnée vers main et que le commit de fusion est ancêtre de main. Une copie transitoire
de tous les fichiers attestés, avec leurs dates, est vérifiée puis
promue via le mécanisme standard. Aucun marqueur ni manifeste n'est
réécrit ; la source historique reste intacte pour les consommateurs
existants. Un paquet avec fichiers étrangers hors manifeste est refusé.
Pour une ancienne installation où le profil hôte est à la racine
nommée par le SHA-256 de son manifeste, utiliser explicitement
`--legacy-split-host` (#764). Le chemin hôte est dérivé de cette empreinte
exacte, jamais d'un chemin libre ; H/D/R du même paquet et
le marqueur hôte attesté sont exigés. Les deux inventaires, volumes et
sources sont vérifiés avant, pendant et après la copie. Le mode
`common` est incompatible avec cette disposition. Aucune source
historique ni identité n'est modifiée.
 Les seules
notes de preuve de niveau racine (nom *.log ou provenance.txt) peuvent
être déclarées avec --retained-note NOM=SHA256 : leur empreinte et
l'inventaire entier sont vérifiés, elles ne sont jamais copiées. Après
validation du consommateur réel et actualisation de ses références, le
retrait historique doit suivre une décision attestée séparée.

Pour les anciennes recettes exclusivement header-only dont le manifeste
se trouve directement à la racine du dossier SHA, utiliser explicitement
`--legacy-common-root` avec un seul manifeste
`common/share/<nom>-artifacts.sha256` et sans notes hors paquet.
Le plan vérifie l'inventaire exact de la racine et le marqueur
`header-only`, puis la transaction place ces mêmes octets sous
`active/common`, sans recalculer le manifeste. Les seuls noms de
métadonnées CMake/PC supplémentaires autorisés sont les formes amont
connues de nlohmann-json et UtfCpp ; binaires, exécutables, redirections
et inventaires divergents restent refusés. Les consommateurs historiques
doivent être migrés et qualifiés avant retrait de leur source.

Promotion #726, le 30/12/2026 : nlohmann-json 3.12.0,
54 fichiers / 966 663 octets, PR historique #453 ; UtfCpp 4.2.1,
15 fichiers / 67 997 octets, #435. Vingt tests de promotion et douze
tests d'inventaire locaux passent. Les 69 fichiers (1 034 660 octets)
ont été copiés octet pour octet depuis les racines historiques vers
`active/common`, sous garde du volume depuis main f122cfe.
Les deux manifestes viennent exactement des verrous wchar/AVC.
Les témoins versionnés Hôte/Debug/Release (C++17, C++20 et CMake)
consomment réellement les chemins communs actifs, 18 cas réussis.
JSON : objets, tableaux, Unicode, CBOR/MessagePack et erreurs API ;
UtfCpp : conversions UTF-8/16/32, non-BMP et itérateurs. OELF D/R
inspectés, aucun PKG ni exécution PS4.
Retrait réel après [Kodi #1055](https://github.com/Nabouna32/Kodi-PS4/pull/1055)
(main 7df84e44), le 30/12/2026 à 20:26 : sous garde et verrou workspace,
preuve du consommateur réel revalidée, 1 325 métadonnées sans ancien
chemin, trois caches Kodi remplacés retirés. Les deux copies
historiques exactes ont alors été supprimées (69 fichiers, 1 034 660
octets logiques). Les deux manifestes wchar/AVC sont intégralement
vérifiés depuis le chemin commun actif après retrait ; aucun SDK,
autre fournisseur ni candidat PKG touché.

Promotion réelle #711 : microhttpd 1.0.11, fabrication 206ebe3,
Debug/Release, 16 fichiers, 3 131 868 octets (PR #340) ; pugixml 1.16,
fa9357a, Host/Debug/Release, 42 fichiers, 2 003 481 octets (PR #429) ; fermeture TLS,
da67dc9, Debug/Release, 334 fichiers, 93 182 526 octets, cinq notes
historiques explicitement conservées à la source. L'identité de fermeture
TLS/MHD et la preuve de compatibilité LLVM du consommateur restent
inchangées. Aucun nouvel export SDK ni PKG. Le consommateur Kodi
[#1038](https://github.com/Nabouna32/Kodi-PS4/pull/1038) a réellement lié
les dix archives actives sur SDK 368109b, ELF
afd88b69aa6204d3797ac9c34acb798217e73a4285becad2c8e9dda01e0b6c98.
Retrait réel #712 : [Kodi #1041](https://github.com/Nabouna32/Kodi-PS4/pull/1041)
vérifie l'équivalence main 630fb965 du build f91be725 (état Piers,
graphe Ninja et ELF exacts), sans le reconstruire ni réétiqueter son reçu.
Sous garde partagé et verrou workspace, 585 métadonnées de consommation
contrôlées sans ancien chemin, les dix archives actives réellement liées,
392 fichiers fournisseur identiques à active. Les seules trois copies
historiques et cinq notes TLS synthétisées ont été retirées :
microhttpd 3 131 868, pugixml 2 003 481, TLS 93 188 526 octets,
total 98 323 875 octets logiques. Actifs revérifiés intacts, aucun SDK,
cache de build ou candidat PKG touché. Les preuves TLS sont conservées dans
[le contrat réseau](network-contract.md#-preuves-historiques-du-paquet-tls-relocalisable-337).

Promotion réelle #719 (30/12/2026, 19:31) : la fermeture de lecture
de DVD/UDF non protégés utilise désormais trois préfixes actifs, sans
changement d'archive ni de manifeste. Les paquets Host historiques ne
sont pas présents dans ces trois installations ; aucune copie hôte
n'est inventée et leurs empreintes restent dans les verrous consommateurs.

| Fournisseur | Fabrication (PR fusionnée) | Fichiers D/R | Octets |
|---|---|---:|---:|
| DVDRead 7.1.1 | da92cc0 (#375) | 50 | 1 282 158 |
| DVDNav 7.0.0 | 62ef10a (#393) | 40 | 1 159 676 |
| UDFRead 1.2.0 | 797c0cf (#373) | 24 | 240 424 |

114 fichiers, 2 682 258 octets logiques ; six manifestes de cible
inchangés. Les sources historiques ont été conservées jusqu'à la
qualification du retrait ci-dessous.
[Le consommateur Kodi #1045](https://github.com/Nabouna32/Kodi-PS4/pull/1045)
a vérifié le préfixe et les trois sondes Orbis, puis lié son ELF Debug sur
SDK 368109b : 10 actions Ninja, aucune recompilation des bibliothèques
précompilées. Les preuves exactes sont dans son guide workflow. Aucun
accès au lecteur physique ni support CSS ajouté, aucun test console.

Retrait réel #719 après fusion Kodi #1045 (main 8e51faba) et
Kit #722 (main 6e894a0), le 30/12/2026, 19:43. Sous garde de volume
et verrou workspace, état/ELF Debug exacts revérifiés sans recompilation,
trois archives réellement liées depuis le préfixe consommateur, 1 284
métadonnées vérifiées (graphe, préfixes, configurations fournisseurs
et autres dépôts concernés). Aucun ancien chemin opérationnel ; les
seules trois copies D/R versionnées du tableau ont été retirées,
114 fichiers identiques à active, 2 682 258 octets logiques.
Les six manifestes historiques ont ensuite été relus et intégralement
vérifiés via les chemins actifs, sans réécriture des verrous. Les autres
versions, le SDK et les candidats PKG restent intacts.

### 🧾 Relire une attestation historique après migration (#721)

Les verrous de compatibilité wchar et AVC sont immuables : ils identifient
la fabrication et les manifestes exacts. Le résolveur
[historical_provider_layout.py](../toolchain/historical_provider_layout.py)
autorise seulement les huit couples famille/révision explicitement promus
octet pour octet (#710/#712, #719, #726). Un dossier historique présent doit
être valide ; une absence permet uniquement la relocalisation explicitement
attestée vers le même profil actif, ou common pour les deux racines
header-only, avec diagnostic et empreinte exacte.
Une redirection, un manifeste différent ou une version non attestée est
refusé. La vérification contrôle aussi les fichiers du manifeste.

Les outils de contrôle wchar/AVC et leurs matrices de reliaison
emploient le même résolveur. Sur le poste de référence, 14 manifestes
actifs ont été vérifiés avec les empreintes historiques, dont six
(HTTP/XML/TLS) retrouvés après retrait de leurs copies versionnées. Les
12 tests couvrent notamment l'absence, le manifeste ou membre divergent,
la redirection et le profil non autorisé. Les anciennes versions remplacées
par des binaires différents ne sont pas déclarées présentes : refaire
leur qualification demanderait de reconstruire les artefacts exacts
depuis leurs verrous et sources. Aucun ancien SDK n'a été reconstitué,
aucune réexécution de la matrice entière ni validation PS4 revendiquée.

Préparer la fermeture qualifiée dans `candidate`, frère de `active`,
sur le même volume. Fournir tous les manifestes exacts déjà attestés
par le lot Kit fusionné et le consommateur, sans réécrire leurs SHA :

```bash
python3 -B scripts/promote-provider.py --family "$FAMILY" \
  --incoming "debug/share/brotli-artifacts.sha256=$NEW_DEBUG" \
  --incoming "release/share/brotli-artifacts.sha256=$NEW_RELEASE" \
  --current "debug/share/brotli-artifacts.sha256=$OLD_DEBUG" \
  --current "release/share/brotli-artifacts.sha256=$OLD_RELEASE"
```

Le plan est en lecture seule. Ajouter `--apply` seulement après
qualification du candidat et contrôle des consommateurs : le script
vérifie main, la totalité des inventaires et la garde disque, puis
conserve les dates des archives/en-têtes identiques et actualise celles
des entrées nouvelles ou changées via le [helper commun](../scripts/promotion-times.py),
puis échange en une opération atomique, sans recopier les archives.
Les compteurs de dates préservées/actualisées sont retournés par le script ;
la décision de réutiliser un objet reste au consommateur. Le
premier export utilise `--current absent`. Le rollback s'effectue
avec les deux ensembles d'empreintes inversés ; aucun profil ou
sous-paquet ne peut disparaître implicitement. Une erreur laisse
les deux répertoires disponibles pour diagnostic.

Le candidat devenu rollback n'est pas un nouveau cache permanent :
ne pas préparer un autre candidat avant la qualification du
consommateur, vérifier son verrou et sa liaison effective après fusion,
puis retirer uniquement l'ancien paquet attesté et non référencé.
L’échange réussi produit un unique reçu de transition, identifiant le
rollback par ses manifestes et inode. Le consommateur appelle la
rétention avec ses verrous sélectionnés, ses manifestes réellement
liés et ses références actives (autres profils et fermetures).
Le plan reste en lecture seule ; le retrait n’est admis qu’après
vérification complète des deux inventaires, en main Kit synchronisée
et sous le verrou commun hérité du consommateur. Les paquets non
promus, références historiques, sources et versions alternatives
ne sont jamais des candidats implicites. Un reçu manquant après
interruption préserve les deux chemins. L’intégration du consommateur
et ses preuves réelles restent suivies dans #579 et Kodi #898.

Les sections suivantes conservent leurs titres, commandes et preuves historiques.

## 🖼️ SDL2_image facultatif

SDL2_image 2.8.12 déclare SDL 2.0.9 comme version minimale ; la recette utilise maintenant le [SDL2 moderne actif](#-sdl2-23210--fournisseur-actif) par défaut. La compatibilité explicite avec SDL 2.0.9 reste disponible sans modifier le sysroot. L’archive officielle et l’empreinte de sa licence sont verrouillées dans [`toolchain/image.lock.json`](../toolchain/image.lock.json).


La cible statique facultative `PS4Kit::SDL2_image` est préparée à partir de l’archive vérifiée. Elle active BMP, GIF, JPEG, LBM, PCX, PNG, PNM, QOI, SVG, TGA, XCF, XPM et XV. JPEG et PNG utilisent le backend stb fourni dans la source. WebP, JPEG XL, AVIF et TIFF sont facultatifs. Les unités sources de ces backends restent présentes uniquement pour fournir les fonctions de repli requises par SDL_image.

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

#### WebP avec le fournisseur Kit

`-DSDL_IMAGE_WEBP=ON` sélectionne le profil H/D/R déjà construit de
libwebp 1.6.0 (`ps4-kit-libwebp/active/<mode>`) avec le backend officiel.
Le Kit vérifie l’inventaire et le SDK consommateur ; WebP::webpdemux et
WebP::webp sont liés, SharpYUV figure dans la fermeture statique sans
membre extrait pour cette lecture. Aucun second décodeur WebP.
Les notices COPYING, PATENTS et AUTHORS sont préservées.
Le parcours source explicite WEBP_ARCHIVE est toujours disponible, mais
les deux modes ne peuvent pas être combinés.

🟢 Six ELF Orbis C/C++ (Debug WebP, Release WebP + AVIF + JXL, Debug OFF),
liaisons et seconde compilation sans travail vérifiées. ⚪ Exécution
matérielle dans la [grille permanente](a-tester.md).

### TIFF avec le fournisseur Kit

`-DSDL_IMAGE_TIFF=ON` active LOAD_TIF avec [libTIFF core 4.7.2](#-libtiff-statique-472--cc-codecs-et-bigtiff)
reconstruit contre les fournisseurs actuels. OFF conserve la recette de
base. Aucun second encodeur JPEG, WebP ou zlib ; les quatre formats
facultatifs peuvent être activés simultanément. Notice libTIFF conservée.

🟢 Six ELF C/C++ (TIFF Debug, TIFF+WebP+AVIF+JXL Release, base OFF).
Archives exactes, sections contrôlées et deuxième Ninja sans travail.
La mire originale TIFF Deflate 170 octets (2×2) a été décodée sur hôte
avec les quatre pixels RGBA exacts par libTIFF historique, indépendamment
de SDL. ⚪ Exécution SDL2_image sur PS4 : voir [grille](a-tester.md).

### AVIF avec le fournisseur Kit

`-DSDL_IMAGE_AVIF=ON` active le backend officiel LOAD_AVIF avec libavif 1.4.2
en profil decode et dav1d actif, sans encodeur AOM. Par défaut : OFF.
Le préfixe stable `ps4-kit-libavif-decode/active/<mode>` conserve la
provenance de fabrication ; la [preuve de consommation](../toolchain/avif-decode-consumption.lock.json)
identifie le SDK et les manifestes exacts. Toute divergence est refusée,
sans substitution silencieuse. `SDL_IMAGE_AVIF_PREFIX` permet une qualification
explicite du candidat avant promotion, avec les mêmes contrôles.

🟢 Liaison Orbis : C et C++ en Debug AVIF, Release AVIF + JXL,
Debug de base sans AVIF/JXL ; six ELF vérifiés, archives exactes,
aucune AOM dans le profil decode, seconde compilation sans travail.
⚪ Exécution PS4 : suivre la grille [des essais](a-tester.md).
Aucune lecture AVIF dans Kodi ni exécution console revendiquée.

## 🖼️ JPEG XL avec les fournisseurs actifs

`-DSDL_IMAGE_JXL=ON` active le backend officiel statique LOAD_JXL
dans SDL2_image 2.8.12 ; OFF conserve la recette de base. La fermeture
libjxl 0.13.0 / Highway 1.4.0 / Brotli 1.2.1 / LCMS2 2.20 est sélectionnée
dans les préfixes actifs D/R, sans compiler une autre bibliothèque.
Le [sélecteur](../toolchain/image-jxl-flags.py) vérifie inventaires
complets, profils, verrou libjxl, identité SDK et dépendances exactes ;
pkg-config isolé fournit les drapeaux et les archives sont toutes
passées par chemin absolu. Aucun chargement dynamique, libstdc++ hôte
ni fallback vers un autre fournisseur.

🟢 Quatre liaisons Orbis D/R C/C++ avec SDL2 2.32.10 actif et
`IMG_LoadJXL_RW`, `JxlDecoderCreate`, `JxlEncoderCreate` réellement
définis ; l'archive Highway figure dans la fermeture de liaison, aucun
membre supplémentaire requis pour le chemin SIMD statique considéré.
Deux liaisons Debug sans option confirment l'absence de JXL ; chaque
second build ne recompile rien. Le [témoin](../toolchain/test-image-jxl.py)
prépare uniquement les sources autorisées et ne conserve pas de build
supplémentaire. Exécution du décodage SDL sur PS4 encore ⚪ : la sonde
génère une mire RGB originale 2×2 en mémoire, vérifie les quatre pixels
RGBA opaques et le refus d'une entrée de deux octets. Aucun fichier
externe ni essai matériel.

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
au minimum : voir la [qualification SDL2 moderne](#-sdl2-23210--fournisseur-actif).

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

Pour vérifier la paire installée avec le SDK actif, exécuter
`./ps4-kit info --provider freetype-rich`. L'attestation distingue une
déclaration d'alias d'une cible importée locale et une véritable dépendance
à la configuration CMake du SDK. Un changement du SDK inutilisé par les
sources de compilation ne force pas la reconstruction des archives ;
la nouvelle liaison du consommateur reste nécessaire. Les preuves et
limites sont suivies dans [#579](https://github.com/Nabouna32/PS4-Kit/issues/579).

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
`-U WEBP_ARCHIVE` à CMake. Sans ce paramètre ni `SDL_IMAGE_WEBP=ON`, la construction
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

Préparer Bash, CMake, Ninja, LLVM (version du verrou SDK), pkg-config et l'archive verrouillée. Construire un préfixe par profil host/debug/release, dans une sortie neuve ; aucun téléchargement ni modification du SDK n'est effectué.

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

Ne pas mélanger de profils, remplacer ou dupliquer la recette par application. Pour les cibles Orbis, consommer le fournisseur actif `ps4-kit-liblzma/active/{debug,release}` en contrôlant son manifeste ; le SDK exporté demeure intact. Le profil hôte historique distinct reste utilisable par ses consommateurs. Pour toute distribution, conserver la notice et respecter les licences des composants effectivement distribués (la bibliothèque est 0BSD, l'archive source complète comporte d'autres licences).

### 🔁 Disposition active (#730)

Le 2026-12-30 20:31 (Paris), promotion à l'identique du paquet construit au commit `ad73f8399674021b823f1f2fffeae5b38a883426` (PR historique #341) : 50 fichiers, 2 173 728 octets. Aucun fournisseur recompilé, aucune modification du SDK. SHA-256 des manifests :

| Profil | SHA-256 |
|---|---|
| Debug | `3d4e1bd94560bac848f259370f86635b3cab59009b9437cefd035cd9f588a4e8` |
| Release | `0da634cb1f8928e675ba446700295329c3e944d4e525a7b223df686c77d8a3f4` |

Requalification avec LLVM 23.1.8 et SDK actif 368109bd : 3 exécutions hôte (compression, erreurs, allocation et cycles multithread) et 6 liaisons Orbis/OELF conformes (C, C++, CMake). Le [résolveur historique](../toolchain/historical_provider_layout.py) accepte uniquement la relocalisation explicitement attestée, avec vérification SHA du manifeste et de ses membres. Après fusion Kodi #1058 (e7af782f), le 2026-12-30 20:48, preuve de liaison main et 1 330 métadonnées actives vérifiées : aucun ancien chemin. Les 50 fichiers (2 173 728 octets logiques) de l'ancien paquet cible ont été retirés sous garde du volume et verrou workspace uniquement après comparaison complète avec active. Les deux manifests historiques sont vérifiés depuis active ; le fournisseur hôte distinct et les sources sont conservés. Aucun SDK exporté ni candidat PKG touché.

### 🧪 Qualification

Sur WSL le 27 décembre 2026, trois builds (hôte, Orbis Debug et Release) ont réussi avec le SDK Kit b72030c (LLVM 22.1.2). Trois exécutions hôte (C, C++ et CMake) ont vérifié versions, compression/décompression CRC64, égalité d'octets, refus d'un flux tronqué ou corrompu, limite mémoire, allocation refusée et deux réinitialisations successives de l'encodeur et du décodeur multithread. En Orbis, le témoin est lié en C/C++ et par cible CMake, six OELF conformes ; mêmes contrôles après copie du préfixe permanent. Cette preuve ne qualifie pas encore l'exécution des threads, les performances ou la compatibilité console. Voir la [grille permanente](a-tester.md).

## 🗜️ Zstandard statique 1.6.0

🟢 **Chemin actif H/D/R (#764, #765).** Les 42 fichiers (8 944 719 octets logiques) de la fabrication cible `431aa4f` et du dossier hôte adressé par le manifeste `54db220b…` ont été promus octet pour octet et modes identiques vers `ps4-kit-zstd/active/{host,debug,release}`. Les trois manifestes correspondent aux verrous Kodi et LibTIFF. Les trois témoins hôte C/C++/CMake ont été exécutés à nouveau depuis le chemin actif (Clang 23).

🟢 **Consommation et retrait.** Kodi [#1086](https://github.com/Nabouna32/Kodi-PS4/pull/1086) a attesté le fournisseur actif et les fermetures cURL, CPython, libarchive et MariaDB, le lien et les symboles Zstd (53 tests ciblés, 10 actions Ninja et CI verte). Sur les deux branches main synchronisées, aucune référence absolue aux anciennes racines dans le graphe actif ni les 130 métadonnées des fournisseurs concernés. Les deux inventaires historiques identiques ont été retirés sous garde le 30 décembre 2026 ; 9 175 040 octets alloués libérés. Les trois manifestes actifs et le résolveur historique D/R ont été contrôlés après retrait. Aucun rebuild Zstd ni test PS4 réel.

La [recette Zstandard](../toolchain/build-zstd.sh) fournit une bibliothèque de compression générale, avec compression, décompression, dictionnaires et threads POSIX. L'[archive officielle](https://github.com/meta/zstd/releases/tag/v1.6.0) (23 novembre 2026) et la notice BSD-3-Clause sont épinglées par SHA-256. Signature détachée vérifiée avec la clé de publication 4EF4AC63455FC9F4545D9B7DEF8FE99528B52FFD (confiance locale non certifiée ; empreinte contrôlée par une référence historique indépendante). Seule la bibliothèque et ses en-têtes sont installés, sans CLI/contrib ni tests amont ; choix BSD selon la double licence BSD/GPLv2. Formats expérimentaux anciens (legacy) non activés.

Le contrat ELF amont prévoit quatre symboles de traces faibles optionnels `ZSTD_trace_*`. Le premier consommateur Orbis lié en ELF était refusé par create-fself, qui exige un fournisseur pour ces imports. La recette fixe explicitement `ZSTD_TRACE=0` sur Orbis, sans introduire de stub ni modifier l'API de compression, et vérifie que l'archive ne réfère plus à ces symboles. Aucun point de trace fictif ni repli silencieux.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM (version du verrou SDK), pkg-config et l'archive verrouillée. Construire un préfixe par profil host/debug/release, dans une sortie neuve.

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

Sur WSL le 27 décembre 2026, hôte et Orbis Debug/Release construits avec SDK b72030c (LLVM 22.1.2). Trois exécutions hôte (C/C++/CMake) vérifient le numéro de version, égalité d'octets compressés/décompressés, défaut de capacité, entrée tronquée, streaming avec deux workers, checksum corrompu et dictionnaire entraîné (identité et refus sans dictionnaire). Six OELF C/C++/CMake des profils cibles sont conformes après correction des traces, puis six depuis préfixes relocalisés. Trace -Wl,-t et `pkg-config --path` vérifient le fournisseur réel. L'exécution sur PS4 reste à réaliser ; voir la [grille permanente](a-tester.md).

## 🎞️ MediaLibrary native 0.13.3 (en cours, #1003)

Le client VLC Android TV épinglé à 1254d0d utilise la bibliothèque [MediaLibrary VideoLAN](https://code.videolan.org/videolan/medialibrary) au commit 8d573499ae79298f772e23bfc46dabf486843c25 et libvlcpp 44c1f48e56a66c3f418175af1e1ef3fd1ab1b118 (LGPL-2.1-or-later). Le cœur C++ est distinct du JNI Android ; il conserve une base indexée, les identités des médias, listes paginées, historique, positions et miniatures JPEG pour LibVLC 3. Le Kit ne réimplémente pas ce moteur.

### Sources et build

Le [verrou](../toolchain/medialibrary-source.lock.json) couvre les 253 blobs natifs (2 324 464 octets, SHA-256 inventaire 704da08afb9ab36c55b4f4d1c4c45a8fa5e88791817243c2c96f03777ee03806) et les commits amont exacts. L'acquisition ciblée exclut les fixtures multimédias, archives de test et sous-modules d'échantillons ; vérifie SHA-1 Git, taille et SHA-256. Si le répertoire est complet, aucune requête réseau. La copie de compilation reçoit uniquement le patch Meson versionné qui consomme xxHash du Kit sur la cible Orbis fixe, au lieu du dispatcher x86 embarqué incompatible avec AVX global ; autres plateformes inchangées.

    python3 -B toolchain/fetch-medialibrary-source.py --directory "$SOURCE"
    python3 -B toolchain/build-medialibrary.py --source "$SOURCE" --sdk "$SDK" --vlc-build "$VLC_BUILD" --output "$OUTPUT" --mode debug
    python3 -B toolchain/test-medialibrary-link.py --sdk "$SDK" --vlc-build "$VLC_BUILD" --medialibrary-build "$OUTPUT"

Utiliser --download uniquement si besoin. Le build initial exige LLVM compatible Kit dans PATH, Meson ≥ 0.56, Ninja, les vrais préfixes SQLite/JPEG/xxHash et le LibVLC 3.0.24 statique déjà construit par le consommateur (en-têtes source et générés). Pas d'installation d'un deuxième LibVLC ni découverte hôte en cible. La commande conserve les empreintes des trois fournisseurs, des archives LibVLC, SDK, sources et patch. Debug seulement pour ce premier jalon ; lien final consommateur et Release distincts. Aucune exécution PS4.

### Réutilisation incrémentale (#1009)

Pour la même source verrouillée, le même patch et le même profil, ajouter --ensure à la commande de compilation. Un export dont les fichiers physiques n'ont pas changé ne lance pas Ninja et conserve le vrai manifeste de construction. Le témoin doit être lié de nouveau avec le SDK actuel ; la preuve de configuration et la preuve de construction restent distinctes. Lors d'un vrai changement, le script réutilise le répertoire Meson/Ninja, reconfigure si les options, chemins ou outils changent et compare les octets des dépendances effectivement consommées. Les objets concernés sont invalidés même si une date identique a été conservée ; les objets indépendants ne sont pas reconstruits. Les nouveaux en-têtes susceptibles de modifier un __has_include ou de masquer un en-tête existant sont aussi pris en compte. Un changement du compilateur impose la reprise des objets ; une origine historique absente ne bloque pas une reprise dont les dépendances sont attestées. Un marqueur de compilation en cours empêche de lier une archive partiellement renouvelée ; --ensure reprend le chantier interrompu. Une nouvelle version de source, de patch ou de profil nécessite une génération distincte (garder l'ancien build jusqu'au nouveau lien). Rien n'est téléchargé pour ces reprises.

🟢 SDK a9b57c9 : les 2 956 fichiers sont inchangés par rapport à 789dc39 ; archive f34fc6cb conservée, témoin 33816f5d exactement reproduit. Un objet généré du seul témoin (Artist.cpp.o, sauvegardé préalablement) a été perturbé avec sa date intacte : la reprise réelle a compilé cet objet et seulement lui, puis recréé l'archive bit pour bit, retrouvant le SHA-256 de l'objet f475759ca28bda1d72a39879260c9ebc989267f0cba0cfbee4676953a309ec1b. Le lien ELF sous export actif reproduit 33816f5d. Tests locaux Ninja réels : changement d'en-tête à date identique, ajout conditionnel, objet altéré ; les objets non concernés restent inchangés. Aucun rebuild de LibVLC, aucune exécution console.

### 🧪 Qualification

🟢 Hôte LLVM 23.1.8, Meson 1.10.1, SQLite 3.46.1, JPEG 2.1.5, LibVLC 3.0.23 : 75 étapes de compilation et témoin [test-medialibrary-host.cpp](../toolchain/test-medialibrary-host.cpp) RC0 avec deux vidéos H.264 originales de 6 s. Index deux vidéos, page d'une entrée, playlist de 501 (500+1), reprise et historique, génération native JPEG 480×276 à position 40 %, vrai motif rouge et blanc confirmé par décodage, identités/reprise/playlist/JPEG après fermeture et réouverture. Des refus convertisseur transitoires ont été observés avant succès ; ils restent visibles. Le test utilise un profil isolé, jamais des données utilisateur.

### 🏗️ Banque LibVLC avant le lien final (#1011)

La preuve de banque produite par [medialibrary_bank.py](../toolchain/medialibrary_bank.py), exporté comme outil hôte bin/ps4-kit-medialibrary-bank (#1040) et attesté par le manifeste SDK, intervient après la vraie compilation et la génération du registre VLC, avant le lien de l'application. Elle atteste le commit des en-têtes publiques, les deux archives du cœur, compat, registre, liste et archives de modules, fichiers PC/version, manifeste SDK et manifestes de fournisseurs. Elle ne prétend pas prouver l'ELF final et n'écrase pas sa preuve. La recette MediaLibrary peut ainsi consommer la banque sans ELF préalable. Si la preuve existe mais ne correspond plus aux fichiers, le défaut est signalé, sans reprendre silencieusement l'ancien ELF ; seule l'absence de banque permet le protocole de témoin historique. Les modifications documentaires seules ne rebâtissent pas MediaLibrary si ses entrées physiques sont identiques. Le consommateur appelle directement l'outil hôte attesté avec --vlc-build et --sdk, sans charger le script d'un checkout Kit mutable. Son ajout ou sa modification est classé explicitement comme entrée hôte non compilée ; la preuve de banque et la liaison finale conservent leurs contrôles d'identité.

Le [témoin de liaison](../toolchain/test-medialibrary-link.py) accepte aussi une source C++17 explicite et un nouveau répertoire de résultats, sans écraser le témoin standard. Les cinq scénarios isolés vérifient la preuve sans ELF, modification d'archive/en-tête, fournisseur/SDK différent, sortie redirigée et refus du repli. La vraie banque historique comportait 303 fichiers et le nouveau témoin isolé reproduit l'ELF de l'adaptateur VLC #208 (SHA-256 3833fa018e6bb055ada5506c2e410812cfd012a4a62bd59457fe1484eb98df65). Le premier raccordement automatique au build VLC est à faire ; pas de preuve concernant une nouvelle banque après build ni exécution PS4.

🟢 Cible : configuration Meson réussie avec SQLite 3.55.0, libjpeg-turbo 3.2.2 et LibVLC 3.0.24. Premier échec dispatcher AVX corrigé en consommant xxHash 0.8.4 du Kit ; deuxième échec en-tête libvlc_version.h généré, désormais inclus depuis le vrai build VLC. Archive statique Debug compilée 72/72, SHA-256 f34fc6cbce7c7e18581106b7f97c34a7331b278584aae271efa204edebf70289 avec SDK 789dc39 (manifeste 2e8346a695253b7dc525ae64c4385b265067058012258021bbdcb1f78b66ea1e). Le [témoin ELF](../toolchain/test-medialibrary-link.py) lié à la banque VLC réelle, SQLite et JPEG du Kit a réussi, SHA-256 33816f5d312f9c2f4e59a5dba74c7bd5122809bf62d8db22114a60ad0f6cbbaa reproduit deux fois ; symboles NewMediaLibrary, sqlite3_open_v2, jpeg_CreateCompress et libvlc_new définis et archives authentifiées dans la carte de lien. XXH_INLINE_ALL est le comportement amont : l'en-tête xxHash du Kit est consommé, l'archive externe non extraite (pas de revendication erronée d'un lien). Témoin non exécuté sur console. Lien de l'interface VLC et Release restent à faire. Un IDeviceLister externe est prévu par SetupConfig : ne pas confondre st_dev ou numéro d'un port USB avec un UUID persistant. Le logger et l'instance partagée LibVLC sont des interfaces natives de la bibliothèque. Vérifier intégration, montage réel et stockage sur console avant toute revendication de fidélité.

## 🗄️ SQLite statique 3.55.0

🟢 **Disposition active (#747).** Les deux paquets cibles déjà qualifiés
par la PR #355 sont promus à l'identique vers
`ps4-kit-sqlite/active/{debug,release}` (28 fichiers, 9 389 118 octets).
Les deux manifestes et le contrat `orbis-vfs-identity-v1` sont intégralement
vérifiés, y compris via le résolveur de preuves historiques qui conserve
les identités du verrou wchar. L'identité SDK historique n'est pas enregistrée
dans le marqueur consulté par info et reste inconnue : le résolveur commun
(#1006) vérifie désormais le contrat VFS, le patch exact, la provenance de
source, le profil, l'inventaire et les métadonnées. Il fournit les arguments
pkg-config/CMake en mode relink_required ; le consommateur doit être lié
réellement, sans affecter une nouvelle identité à l'archive.
Huit liens C/C++ Debug/Release SQLite et JPEG ont été vérifiés avec le SDK
8e31817, ainsi que les quatre exécutables CMake correspondants, dont TurboJPEG.
Pour SQLite, manifestes Debug 6e239c594f5555730fbe6183dcb16bcd50f4f11ad8afe8fa647801e2deb5f537,
Release 89e97e34d187ac826c131bf29a789e6dda2fe6272184a03fe905d57f2a711b76,
archives b9df0d961dbb94fdf16b1fab6401a731b7cd509b685352e5c743bc10dc5e69fc
et 3e5344f8f135669a23633099b1fa8f83b937a4901c4ba0df252770742ca8cbc0
effectivement sélectionnées. Aucune base réelle lue ou modifiée, aucun
rebuild ni essai PS4.

🟢 **Retrait historique après consommation.** Kodi [#1076](https://github.com/Nabouna32/Kodi-PS4/pull/1076)
consomme SQLite actif (et le contrat de fermeture Python) ; la liaison
Debug de [#1078](https://github.com/Nabouna32/Kodi-PS4/pull/1078) et
la configuration sur main `e0b6fdbb` attestent l'archive effectivement
liée. Les 28 fichiers de la génération `f3bd082` étaient identiques
aux paquets actifs Debug/Release, SHA-256 et tailles compris. Après
contrôle des références et sous les verrous volume, workspace et
recettes SQLite/Python, cette seule copie a été retirée le 30/12/2026
(9 539 584 octets alloués). Le résolveur historique vérifie encore
les manifestes exacts des deux profils. La génération distincte
`7193cd2` n'est pas couverte par cette preuve et reste hors retrait.
Aucune recompilation ni validation matérielle.


La [recette SQLite](../toolchain/build-sqlite.sh) fournit l'amalgamation **3.55.0** du 7 décembre 2026, [archive officielle](https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip) verrouillée par SHA3-256 publié et SHA-256 calculé. Le code distribué par le projet est [dédié au domaine public](https://sqlite.org/copyright.html) ; le paquet conserve la notice des sources. Le Shell SQLite n'est pas compilé.

Le [projet CMake générique](../toolchain/sqlite/CMakeLists.txt) impose VFS Unix et threads POSIX sérialisés (SQLITE_THREADSAFE=1), garde JSON natif et WAL ainsi que FTS3/4/5, RTree/Geopoly, métadonnées des colonnes, fonctions mathématiques, DBSTAT, Session/préupdate, notification et STMTVTAB. Le chargement dynamique non qualifié est explicitement omis (SQLITE_OMIT_LOAD_EXTENSION, absence des symboles load_extension vérifiée). Les applications peuvent enregistrer des extensions intégrées autorisées explicitement ; aucun chargement arbitraire de code.

### 📁 Contrat VFS Orbis (#354)

Le [patch VFS](../toolchain/sqlite-3.55.0-orbis-vfs.patch) est appliqué à l'amalgamation verrouillée. Le profil hôte qualifie la même adaptation ; aucune résolution de liens symboliques n'est revendiquée quand lstat/readlink ne sont pas disponibles (contrat ENOSYS). La normalisation lexicale des chemins est conservée, le dernier composant est ouvert avec O_NOFOLLOW. Utiliser uniquement des chemins physiques autorisés, sans dépendance à des liens symboliques ; l'option explicite SQLITE_OPEN_NOFOLLOW, qui promet également la vérification des composants parents, est refusée par SQLITE_CANTOPEN_SYMLINK sur le VFS Unix intégré. Pas de repli qui prétend avoir résolu un lien.

Le déplacement est contrôlé avec device/inode. Si stat masque l'inode (zéro), ouvrir en lecture seule et non bloquant, vérifier fstat et l'identité réelle, sans comparer les longueurs. Conserver les descripteurs du bon inode jusqu'à la fin des verrous POSIX ; ne jamais les réutiliser pour une autre ouverture. Un fstat nul/erroné échoue : aucune identité inventée. Si l'inode du descripteur est inconnu, le garder en quarantaine sous mutex jusqu'à fermeture du dernier inode suivi, refuser de nouvelles ouvertures/probes ambiguës (les appels déjà en vol peuvent encore être mis en quarantaine). L'application doit journaliser l'erreur et fermer/reprendre proprement ; ne pas ignorer un résultat HAS_MOVED.

SQLite conserve les options génériques TEMP_STORE=3 (temporaires en mémoire), DEFAULT_MMAP_SIZE=0x10000000 (limite initiale de mapping 256 Mio, pas une réservation de mémoire physique), FTS4 et Geopoly. L'amalgamation 3.55.0 utilise MAP_SHARED ; ne pas imposer MAP_POPULATE ni précharger les pages. Le profil effectif et l'usage des ressources restent à mesurer sur console.

### 📦 Préfixe et consommation

Préparer Bash, patch, unzip, OpenSSL pour l'empreinte SHA3, CMake, Ninja, LLVM (version du verrou SDK), pkg-config et l'archive verrouillée. Construire un paquet par profil host/debug/release, dans une sortie neuve.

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

Préparer Bash, CMake, Ninja, LLVM (version du verrou SDK), pkg-config, patch et archive verrouillée ; construire host/debug/release dans une sortie neuve.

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

Préparer Bash, CMake, Ninja, LLVM (version du verrou SDK), pkg-config et l'archive verrouillée. Construire un paquet par profil host/debug/release, dans une sortie neuve.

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


## 🐍 CPython statique 3.14.11 (#338)

Le Kit fournit le runtime générique [CPython 3.14.11](https://www.python.org/downloads/release/python-31411/) (maintenance du 8 décembre 2026). Archive officielle SHA-256 et identité Sigstore vérifiées ; notice CPython, documentation des logiciels incorporés, notices HACL* et mpdecimal conservées. Pas de sources tierces ni binaire commis dans Git. La branche 3.14 est conservée pour la compatibilité des applications existantes ; une migration 3.15 demande une qualification ABI séparée.

Le [configure](../toolchain/configure-cpython.sh) utilise le LLVM verrouillé du Kit (23.1.8 pour la qualification #357 ci-dessous), les manifestes, profils et métadonnées des fournisseurs exacts : SQLite 3.55.0 VFS Orbis, OpenSSL 3.5.10, Expat 2.11.0, bzip2 1.0.8, XZ/liblzma 5.8.5, Zstandard 1.6.0, zlib 1.4 du SDK1bec123 et fournisseur hôte Kit 1.4 explicites, identité zlib comparée au fournisseur OpenSSL. Les anciens paquets b72030c/zlib 1.3 restent immuables. Libffi 3.8.3 appel-only est vérifiée mais non liée : _ctypes requiert des callbacks exécutables indisponibles. Le [patch Orbis](../toolchain/cpython-3.14.11-orbis.patch) identifie le triplet et adapte deux inclusions, conserve le GIL standard et l'ABI wchar_t 16 bits ; implémentation pthread des verrous sans présumer les sémaphores POSIX. Le [patch FD](../toolchain/cpython-3.14.11-fd-check.patch) active le contrôle POSIX opt-in précédent en hôte et cible : pas de cache de succès atomique entre descripteurs, relecture effective et propagation des erreurs de _Py_set_inheritable. Le header canonique Kit est consommé depuis la source versionnée lors du build, copié avec son empreinte et patch dans le manifeste ; le SDK exporté actif ne change pas. Aucun contournement de validation des fd, aucun chemin propre à une application.

### 🧵 Synchronisation CPython Orbis (#605)

Le 29/12 à 22:30, Kodi Debug `68b1014689` a subi une erreur fatale `_PySemaphore_PlatformWait` (EINVAL 22) à la relance ; une relance ultérieure réussit. Le profil cible définissait déjà `HAVE_BROKEN_POSIX_SEMAPHORES=1` pour `thread_pthread.h`, mais `pycore_semaphore.h` ne consultait pas cet indicateur. Le [correctif Orbis](../toolchain/cpython-3.14.11-orbis-semaphore.patch) applique le même contrat au parking lot et conserve le backend pthread amont (mutex + condition). Les erreurs inattendues de verrou/attente restent fatales et visibles, sans transformer EINVAL en timeout. Aucun changement de comportement hôte ni de profil Kodi. Le [témoin hôte](../toolchain/test-cpython-parking-lot.py) compile les fonctions CPython exactes et valide réveil avant attente, timeout, attente finie/infinie, destruction et injection EINVAL. Les deux sources de départ ont été comparées à l’archive verrouillée avant le delta incrémental. D/R : archive reconstruite, `parking_lot.o` n’importe plus les sémaphores POSIX, `pthread_cond_timedwait` est référencé ; qualification C/C++/CMake et chemin explicite (4 OELF par mode) réussie. Manifestes du candidat : Debug `8075cc331e0bca51c6b75c2c487feef0c1046a406ce817b0ddb3700baf05394b`, Release `18ba7ba9d1cfc42dbf003c781ae6d543ad09fbad9d628164463ad5bc240c6401`. Le SDK actif reste inchangé, la qualification consommateur Kodi et le retest matériel sont distincts et nécessaires.

### 📦 Préfixe et consommation

Préparer Bash, LLVM du verrou, Make, CMake/Ninja, pkg-config, patch, create-fself, archive verrouillée et un Python hôte **3.14.11** exact. Réutiliser cet interpréteur de build unique, sans le modifier pour tester les patches du fournisseur. Pour l'amorçage hôte, construire les sources amont dans une sortie distincte avec configure --disable-shared --without-ensurepip --disable-test-modules et make. Les paquets de qualification hôte utilisent leurs propres bibliothèques Kit et la zlib statique hôte Kit 1.4 (pas l'archive Orbis).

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

### 🔧 Politique de descripteurs applicative et sockets Orbis (#357)

Le [patch fournisseur](../toolchain/cpython-3.14.11-orbis-fd-policy.patch) conserve la vérification stricte par défaut. La nouvelle API d'intégration `PyPS4Kit_SetFdCompatibilityPolicy` est à configurer avant initialisation, sur un seul thread, avec callback et contexte vivants jusqu'à la fin de l'interpréteur. Le callback n'est consulté qu'après un **EINVAL** de contrôle du non-héritage, pour une ouverture directe possédée en lecture seule avec O_CLOEXEC, ou une création fraîche de socket INET/INET6 stream/datagram. Les écritures, l'opener personnalisé, les autres familles, accept/socketpair et les erreurs autres qu'EINVAL gardent le comportement strict. L'application décide explicitement ses ressources ; aucun chemin Kodi ou règle de permissions n'est incorporé au Kit. Un choix positif ne prétend pas que CLOEXEC a été observé. La politique peut être réinitialisée hors exécution ; modification pendant l'initialisation/exécution non autorisée.

Pour les sockets Orbis seulement, `internal_setblocking` appelle le [contrat socket](../runtime/ps4-kit/socket.h) qui demande SO_NONBLOCK (option 0x1200 de l'adaptation Kodi existante, valeur int) à setsockopt. Le retour et l'erreur sont contrôlés, sans assimiler les sockets aux fichiers/pipes ni conclure à un résultat matériel. Le contrat POSIX strict `fd.h` reste inchangé pour les autres consommateurs. L'en-tête socle sera présent dans un prochain export SDK ; l'actuel manifeste SDK n'est pas retagué.

Qualification du 29 décembre, LLVM 23.1.8 et SDK actif d0dc74a (manifeste 5126c8466e5e6f4a20872db1af9e19cb9936f6bbb6ee5bb2a1bb117de8c33884) : source officielle gzip SHA256 f5ef0f2eee3292c1f4bc08318f5325fa1fbb050d1f1182ec44f261492281a1c4, bootstrap hôte 3.14.11 construit une fois. Le [témoin hôte](../toolchain/test-cpython-policy-host.py) recompile uniquement trois unités du code officiel patché, lie les objets réels au bootstrap intact et injecte EINVAL/EACCES dans fcntl64 : défaut strict, acceptation lecture directe et socket INET choisies, refus écriture/opener/socketpair/autres familles, API non modifiable en cours d'exécution. PASS, aucune exemption générale. Le [témoin pur C/C++](../toolchain/test-cpython-fd-policy.sh) passe sous ASan/UBSan et se lie en Debug/Release Orbis ; valeur/longueur/erreurs du setter simulées.

Deux candidats cibles, 300 fichiers attestés chacun, ZIP standard identique (150d6c078d3d517b8219879c608b1e6c9d5b7a8d5cd507959f48f990e38cb5d8), builds et consommation C/C++/CMake avec chemins explicites, huit OELF conformes :

| Profil | SHA256 manifeste | SHA256 archive statique |
|---|---|---|
| Debug | 87f56aeec79bedb0096eb71fc4d0adba990974be9a01d63a24eb7be573eae189 | f2fde69c7ca89c225c8d2b678eb18e710a7c9f5653be137c1fe406c45021498f |
| Release | 1836b7dbdea0e40deb36c2452b6c8aa26e2e422d06141ef0110afb64d03201c0 | a8f02141c5167da610e90cafccfd8920eca8f26e8b883ef4b5d44b3bf5531616 |

Le test fournisseur accepte le profil explicite `fd-policy` et vérifie l'API/les empreintes. L'ancien paquet hôte n'est pas reconstruit pour ce lot : le témoin hôte ci-dessus valide réellement les nouvelles unités ; aucun paquet hôte 3.14.11 enrichi n'est annoncé. La migration Kodi reste [#705](https://github.com/Nabouna32/Kodi-PS4/issues/705), aucune exécution PS4 réelle.

> [!WARNING]
> Le build configure les modules statiques compatibles à la liaison ; ce n'est pas une validation des comportements matériels. _ctypes, _multiprocessing, _posixshmem/_posixsubprocess, curses, dbm/gdbm, readline et Tk sont désactivés (closures, services, dépendances ou UI non qualifiés) ; _uuid reste explicitement désactivé partout (aucun libuuid système implicite). _remote_debugging et process_vm_readv sont aussi désactivés dans ce profil : la sonde de liaison Orbis seule annonçait PROCESS_VM_READV_SUPPORTED=1, contrat de lecture de mémoire d’un autre processus non qualifié ; ce choix ne prétend pas que le symbole soit absent. Test modules et chargement d'extensions dynamiques omis. Les capacités des modules socket, FD, chemins, mmap, processus/permissions et les ressources standard (certificats/TZ externes) restent à vérifier selon le système réel ; ne jamais masquer un échec système ni supposer qu'un add-on binaire fonctionne. **La migration d'un consommateur exige sa qualification propre [#357](https://github.com/Nabouna32/PS4-Kit/issues/357)**. Le candidat logiciel ci-dessus apporte le contrat opt-in ; les primitives socket et FD/FileIO ne sont pas déclarées validées sur matériel. Ne pas adopter de constante de socket arbitraire, ignorer globalement _Py_set_inheritable ni exempter des fichiers sans contrôle ; une politique applicative explicite conserve les erreurs et droits. Chaque consommateur valide ensuite ses extensions et son cycle de vie avant migration. Les essais matériels restent tous ⚪ dans la [grille permanente](a-tester.md).


## 🗜️ Brotli statique 1.2.1 (#362)

Le [fournisseur Brotli](../toolchain/build-brotli.sh) fournit l'encodeur, le décodeur et le dictionnaire commun pour les protocoles et fichiers compressés, sans CLI. [Version officielle 1.2.1](https://github.com/google/brotli/releases/tag/v1.2.1) (21 octobre 2026), commit db24a98aed38a16de78cc05ca15cdd8dc2a0d92d et archive codeload verrouillés par SHA-256, commit non signé (aucun asset source signé). Licence MIT vérifiée et conservée. Ne pas dupliquer ces trois archives dans chaque recette consommatrice.

### 📦 Préfixe et consommation

Préparer Bash, CMake, Ninja, LLVM (version du verrou SDK), pkg-config et l'archive verrouillée. Construire chaque profil dans un répertoire neuf hors export SDK actif, contrôles et métadonnées relocalisables.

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

🟢 **Disposition active fmt/spdlog (#741).** Les fournisseurs historiques
des PR fusionnées #487 et #489 sont disponibles sous
`ps4-kit-fmt/active/{host,debug,release}` et
`ps4-kit-spdlog/active/{host,debug,release}`. Les manifestes H/D/R et les
405 fichiers (17 358 192 octets logiques : 93 fmt, 312 spdlog)
sont inchangés ; la fermeture spdlog-fmt est égale aux trois empreintes
fmt. Promotion sous garde disque sans rebuild ; 47 familles/97 paquets
actifs vérifiés sur le SDK 368109b, zéro erreur.
Les paquets avaient été qualifiés avec le SDK historique 1bec123 et
n'enregistrent pas son empreinte dans le marqueur utilisé par `info`.
La génération stricte d'arguments pour un SDK différent reste refusée ;
la consommation existante de Kodi est vérifiée séparément via ses
manifestes exacts. Les six manifestes de la preuve AVC historique peuvent être retrouvés
dans cette disposition par le [résolveur exact](../toolchain/historical_provider_layout.py)
(#743), profil hôte compris uniquement pour fmt/spdlog : 14 tests et
six vérifications réelles des membres actifs réussis, anciens verrous
inchangés. La consommation Kodi #1071 est fusionnée (main 26a1da64,
CI verte, liaison Debug attestée : 2/29 recettes, 12 actions Ninja).
Sous verrous de volume, workspace et recettes, la preuve de liaison
de main et les inventaires complets des deux anciens préfixes ont été
vérifiés, les archives fmt/spdlog identiques apparaissent dans le
graphe et les six manifestes sont résolus depuis active après retrait.
Les seules deux copies historiques ont été supprimées : 18 386 944
octets alloués récupérés (4 366 336 fmt, 14 020 608 spdlog), aucun
paquet actif, SDK ou artefact de test supprimé (#579). Aucun nouvel essai console.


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

🟢 **Préfixes actifs H/D/R (#830).** TinyXML legacy 2.6.2 (36 fichiers,
1 447 350 octets) et TinyXML2 11.0.0 (42 fichiers, 1 014 824 octets)
ont été déplacés à l'identique vers leurs `ps4-kit-<famille>/active/<mode>`.
Les six empreintes du [verrou AVC](../toolchain/avc-sdk-compatibility.json)
restent valides ; aucune reconstruction des bibliothèques ni modification
des API ou du correctif de TinyXML2. Sept témoins hôte réussis et quatorze
ELF D/R contrôlés : C++17/C++20/CMake, y compris coexistence des deux
API et sélection exclusive legacy ou moderne. Utiliser TinyXML2 pour
les nouvelles applications, legacy seulement lorsque requis.
⚪ Aucune exécution PS4.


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

🟢 **Disposition active (#759).** Les trois profils déjà qualifiés par #493
sont copiés à l'identique vers `ps4-kit-pcre2/active/{host,debug,release}`
(786 fichiers, 21 197 183 octets logiques, manifestes exacts).
Le résolveur de preuves historiques AVC accepte uniquement cet emplacement
actif avec les mêmes identités H/D/R ; toutes les archives, notices,
métadonnées et modes sont conservés. Le producteur a promu sous garde
sans recompiler. Kodi [#1082](https://github.com/Nabouna32/Kodi-PS4/pull/1082)
fusionnée et CI verte consomme réellement le fournisseur actif
(main `d0705117`, lien Debug attesté, 8 bits uniquement). Les 786 fichiers
et modes H/D/R étaient identiques. La copie historique `0a31024` a été
retirée sous garde volume, workspace et recette PCRE2 le 30/12/2026
(23 117 824 octets alloués libérés), après contrôle exhaustif des chemins
connus et preuve réelle. Le résolveur historique vérifie toujours les
trois manifestes et leurs contenus exacts après retrait. Le PC et
pcre2-config sont relocalisables pour les trois profils. `info --all-providers`
vérifie 51 familles / 106 paquets actifs sans erreur. Pas de modification
Unicode/JIT ni de preuve matérielle supplémentaire.


Fournisseur générique C/PIC, largeur 8/16/32 et POSIX, interpréteur Unicode uniquement. [Release officielle 10.50](https://github.com/PCRE2Project/pcre2/releases/tag/pcre2-10.50) : archive et signature SHA exacts, tag signé et archive VALIDSIG BACF71F10404D5761C09D392021DE40BFB63B406 (primaire A95536204A3BB489715231282A98E77EB6F24CA8, clé Ubuntu keyserver, confiance locale non certifiée), licence BSD-3-Clause avec exception PCRE2 et notice scripts CMake conservées. Aucune activation JIT, mémoire exécutable, fuzz, grep ou outil de commande cible. Pas de dépendance externe système.

```bash
./toolchain/build-pcre2.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/package-pcre2.sh "$MODE" "$OUTPUT"
./toolchain/test-pcre2.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
```

PC libpcre2-8, libpcre2-16, libpcre2-32, libpcre2-posix relocalisés et PCRE2_STATIC ; pcre2-config local au préfixe, sans rpath. CMake : PCRE2_USE_STATIC_LIBS ON, importer PCRE2 10.50.0 EXACT CONFIG depuis préfixe exact, utiliser PCRE2::8BIT, PCRE2::16BIT, PCRE2::32BIT, PCRE2::POSIX à la demande. Le PC/version d'API est 10.50 ; CMake annonce 10.50.0. Profil incompatible ou fournisseur concurrent refusé. Migration historique 10.47 à vérifier (contrat callout amont modifié, erreurs utilisateur <= -1000) ; aucune migration implicite.

H/D/R C/C++/CMake 3/3 initial, relocalisé et permanent. Hôte : lettre BMP et supplémentaire, captures et offsets UTF8/16/32 exacts, NOMATCH ordinaire, POSIX groupe, CONFIG_UNICODE=1 et CONFIG_JIT=0. Cache/build config confirme JIT absent et aucune référence undefined mmap/mprotect/memfd_create/shm_open dans les quatre archives H/D/R. Six OELF D/R par étape (segments et section dynamique contrôlées), refus profil cible sur hôte. Aucun test de reproduction de vulnérabilité ni test PS4 réel. Préfixes immuables 0a31024 sur SDK1bec123, 261 fichiers chacun : manifestes H 8c415ad2fbfe076cc46731320418af46185b65222af1c9c1bcbcb2749b8f14cb, D d1548c1687546f67bfbb6458e02791e63c104fa771bc360e588fe4a2ed15c59f, R 27b89e96a9e0f1e8da6a80a129bcbfbf089a0ba4af7c40190714ccb1b97f315a.

## 📦 LZO statique 2.10

🟢 **Préfixes actifs H/D/R (#832).** LZO 2.10 (75 fichiers,
1 861 977 octets) et fstrcmp 0.7.D001 (36 fichiers, 360 775 octets)
sont relocalisés octet pour octet sous `ps4-kit-lzo/active/<mode>`
et `ps4-kit-fstrcmp/active/<mode>`. Les six empreintes du
[verrou AVC](../toolchain/avc-sdk-compatibility.json) restent valides.
Six témoins hôte réussis (compression/décompression, scores et quatre
appels concurrents à locale stable), douze ELF D/R inspectés via
C/C++/CMake ; aucune reconstruction des bibliothèques. Correctif
amont LZO et workspace par appel fstrcmp conservés. ⚪ Exécution
PS4 non réalisée.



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

### 🧱 Deux versions actives, recette unique (#834)

🟢 Version générale 26.12.11 : 132 fichiers H/D/R relocalisés
octet pour octet sous `ps4-kit-flatbuffers/active/<mode>`; trois
manifestes historiques AVC conservés. Version Piers 23.3.3 :
`ps4-kit-flatbuffers-piers/active/<mode>`, source locale identique au
[verrou Piers](../toolchain/flatbuffers-piers.lock.json) (SHA512 Kodi
et SHA256 vérifiés), licence Apache-2.0. Correctif CMake minimal :
charger CheckSymbolExists hors du test de locale désactivé sur cible ;
aucun changement du produit. Le témoin tient compte du contrat JSON
booléen en 23 et pointeur d'erreur en 26, sans masquer les erreurs.

Choix explicite `PS4_KIT_FLATBUFFERS_VARIANT=piers` pour build,
package et test ; variante générale par défaut. Ne pas combiner
une version de flatc avec les en-têtes de l'autre. Le flatc Piers
est compilé depuis source LLVM 23.1.8 (40 tâches, 17 s, puis zéro),
le parser est hôte uniquement ; 132 fichiers H/D/R attestés
([manifestes](../toolchain/flatbuffers-piers-artifacts.json)).
Les douze ELF D/R et six témoins hôte des deux versions réussissent
après promotion. Le binaire de mire généré est identique
`83b5c3408894a0b997b3446584a508995d82bad140e811156bda134108366d22`.
Le nouveau flatc 23.3.3 génère depuis les sources Piers les deux
en-têtes RetroPlayer savestate/video strictement identiques à
l'ancien flatc 23.3.3 précompilé. La migration effective Kodi reste
un lot distinct. ⚪ Aucune exécution PS4.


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

🟢 **Consommation active (#1006).** Le résolveur commun vérifie l'inventaire, le verrou source, le profil, le contrat de compilation, la configuration CMake et l'identité exacte zlib. Il expose les arguments pkg-config/CMake vérifiés (voir aussi [SQLite](#-sqlite-statique-3550)), sans inventer une origine SDK aux paquets historiques. Liens réels C/C++ et CMake D/R réussis sous Kit 8e31817, manifestes Debug 6bec5efa5d6a2ec40cac2c50183230dc0f7e107893ccdb5fcba41d71eb3f82fd, Release f094930b4081e2ee605e607659a87092b7dbe6f2f210f0e4929efae7314cd783, archives JPEG 12a1dafe78aa245292e1d1c7df14acfff2c1905bd05f13248a0f14deeddfc6c4 et 78edfdc9470e5b760cbae02a9622197f01d5c6e6932c02e807aed225d43821b8. Les archives sont conservées, nouveau lien consommateur requis, pas de test PS4.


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

Paquet historique `ps4-kit-libtiff/dc96b6edea1780157951b825d38ee4662db416c7/{host,debug,release}`, 17 fichiers plus manifeste par profil ; identités historiques SHA-256 H `9471d0bf89be7c1d23f570b78d85966c76e0b7731b2b483fcfa53320a44df4e6`, D `e9913513db83e1ba4a32584cddd15c0738c07095c88a89c114d63d386a913997`, R `dcd8467662307b7a2939716304fd8ca49f46cc3292fa2f6cc3719220a93f7dae`. SDK et anciens paquets non modifiés ; aucune migration implicite de consommateur.

### 🧩 Fermeture core active pour le SDK actuel (#818)

Les versions amont sont inchangées mais zlib 1.4 et libjpeg-turbo 3.2.2
actifs ont une identité binaire différente de l'ancien paquet. Aucun
retag : seul TIFF est reconstruit D/R, avec la même source/notice/patch
attestés. `PS4_KIT_TIFF_CLOSURE=active` sélectionne le
[verrou de fermeture](../toolchain/libtiff-active-providers.json) ;
le mode historique reste explicite ; le profil riche actif utilise une fermeture distincte.
Les cinq fournisseurs (zlib du SDK, XZ, Zstd, JPEG et WebP actifs)
restent partagés. Les deux exports ont 20 fichiers chacun :
[preuve exacte](../toolchain/libtiff-active-artifacts.json).
D/R sélectionnés sous `ps4-kit-libtiff/active/<mode>`; hôte historique
relocalisé strictement à l'identique, sans recompilation de ses archives.
Les anciens D/R ont vocation à être retirés après attestation du consommateur ;
les empreintes historiques restent consignées, sans substitution silencieuse.

🟢 46 tâches Ninja par profil, tous les codecs core conservés (y compris
JPEG 8/12), dix témoins C/C++/CMake et stream liés et inspectés sans
création de PKG ; deuxième Ninja zéro travail. Aucun test matériel.
Le [raccord SDL2_image](#tiff-avec-le-fournisseur-kit) réutilise cette fermeture.

### 🗺️ Profil TIFF riche avec LERC et libdeflate

#512 conserve la source et la fermeture précédente, ajoute les fournisseurs [LERC 4.3.1](#-lerc-statique-431--compression-raster-numérique) et [libdeflate 1.27](#-libdeflate-statique-127) par leurs manifestes H/D/R exacts. L'ancienne recette accepte toujours les cinq racines de base ; ajouter à la fin de chaque commande les deux racines supplémentaires `"$LERC" "$LIBDEFLATE"` sélectionne et vérifie le nouveau profil. CMake : `TIFF_FEATURE_PROFILE=rich`, `TIFF_LERC_ROOT` et `TIFF_LIBDEFLATE_ROOT` explicites ; sélection riche implicite refusée. PC libtiff-4 et libtiffxx-4 restent à 4.7.2, utiliser exclusivement le préfixe du profil voulu avec les sept fournisseurs exacts, `--static`. Fermeture C++ LERC explicitement propagée : libc++/libc++abi du SDK tracées, aucune libstdc++ en cible.

Hôte : les treize scénarios de base et stream C++ restent réussis, plus trois TIFF LERC RGB exacts sans compression additionnelle / Deflate / Zstd (909/475/471 octets, paramètres relus), raster LERC flottant Zstd 378 octets et erreur max 0,009870 ≤ 0,01, Deflate explicite zlib et libdeflate. Les wrappers du témoin comptent zéro appel libdeflate avec zlib, un appel compression et un appel décompression avec libdeflate sur strip complet. L'amont peut utiliser zlib pour les opérations partielles, niveau 0 ou capacité insuffisante ; ne pas assimiler activation à accélération de toutes les opérations. Aucune mesure PS4. JBIG reste désactivé.

H/D/R cinq sondes chacune depuis construction, fermeture relocalisée et permanent ; dix OELF D/R par phase, anciennes archives core revalidées 5/5 H/D/R sans mutation. Paquet riche `ps4-kit-libtiff-rich/6f3d87d3f7cf513e438b38a8a0694af14d675c16/{host,debug,release}`, 18 fichiers par profil ; manifestes H `e5af230cdebbb20e1ca3f78fa10f3c9cb1a11d095775a5936f170f08bbc37802`, D `8304b39d1cda2ef57c78d60d4bfa024ec8bd329a2c6de756a30a2617e91ec553`, R `860e48f7d9df887fcd47e16220d0c83660b3136efd700b9a1d5ec3cafe5962dd`. SDK et paquet core immuables, aucune migration consommateur automatique.

### 🧩 Fermeture riche active pour le SDK actuel (#824)

🟢 LERC et libdeflate sont promus octet pour octet H/D/R vers
`ps4-kit-lerc/active/<mode>` et `ps4-kit-libdeflate/active/<mode>` (69
fichiers). Les seuls TIFF D/R sont reconstruits : 46 tâches Ninja
chacun, puis zéro travail ; 21 fichiers par profil. L'hôte riche
est déplacé sans modification. Les 61 fichiers TIFF riche H/D/R
résident dans `ps4-kit-libtiff-rich/active/<mode>`. La
[fermeture riche](../toolchain/libtiff-rich-active-providers.json)
réutilise le contrat core et ajoute deux dépendances exactes ; les
[manifestes D/R](../toolchain/libtiff-rich-active-artifacts.json)
diffèrent des historiques, conservés comme preuve et non comme alias.

Utiliser `PS4_KIT_TIFF_CLOSURE=active-rich` pour la recette explicite
ou `./ps4-kit info "$SDK" --provider libtiff-rich --cmake-args debug`
(et `--pkg-config-args release` pour la liaison PC). Les deux variantes
TIFF sont mutuellement exclusives dans une application ; SDL2_image
continue à utiliser core. Les dix ELF C/C++/CMake et stream passent
après promotion, quatre ELF consommateurs supplémentaires à partir
des arguments info, avec chemins exacts de LERC, libdeflate, libc++
et libc++abi. ⚪ Exécution PS4 non effectuée. JBIG reste OFF.

## 🎧 TagLib statique 2.3.2

**Diagnostics Orbis (#975).** Le SIGSEGV réel VLC 01.12 a été symboliqué avec l’ELF reproduit SHA-256 exact 28ec5ee7… : lecture EBML d’un MKV → listener TagLib par défaut → std::cerr → basic_ostream::sentry, vtable nulle. Le [patch Orbis](../toolchain/taglib-orbis-diagnostics.patch) utilise le canal de diagnostic existant du Kit, conserve le message UTF-8 et le listener configurable, ne modifie ni démarrage ni flux globaux C++. En Release, politique de diagnostic inchangée. Hors Orbis, source amont inchangée. [Témoin hôte](../toolchain/test-taglib-debug-listener.sh) Debug/Release simulé : message littéral avec %, callback personnalisé et réinitialisation vérifiés. D/R reconstruits avec SDK f809872, sans toucher aux autres fournisseurs ; 5 témoins C/C++/CMake chacun et contrôles OELF réussis (avertissement Debug historique inchangé). Le membre tdebuglistener Debug référence sceKernelDebugOutText et non std::cerr ; en Release aucune référence au log ni à std::cerr. Manifestes D 579b5cd7f2d076f391ba70f86579a590e755e515d0443d81f83ad6a902c953f6, R 059631d74f3263174ae5d59b97776414f1d4bee6dfbb8517d8ce8ceec81f6eb4. La sélection consommateur via info vérifie maintenant le profil, l’inventaire TagLib, UtfCpp actif et les entrées zlib effectives ; elle ne bloque plus un fournisseur uniquement parce qu’un ancien paquet n’a pas enregistré le manifeste SDK. Un nouveau paquet enregistre son identité de construction réelle, sans la réécrire à chaque export. Les arguments PC/CMake D/R ont été validés avec les archives inchangées du fournisseur corrigé. Nouvel essai PS4 à réaliser.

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

Quatre [mires originales](../toolchain/make-test-libavif-fixtures.sh) 32×24 : YUV444 avec alpha à 8/10/12 bits, échantillons exacts et conversions RGBA↔YUV exactes, Exif/XMP originaux intacts (2838/1866/1869 octets) ; YUV420 8 bits (525 octets), plans exacts, conversion RGB écart≤1. Génération répétée et bytes identiques, lecture dans le profil decode réussie, tentative d'encodage renvoie NO_CODEC_AVAILABLE. En-tête invalide refusé. Pas d'animation, ICC, gain map, grande image ou mesure de performances qualifiés ici ; aucun test sur console. Le profil decode est également consommé par SDL2_image via son option facultative.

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

**Paquet actif LLVM 23.1.8 (30 décembre, SDK réseau 1813019).** LibRaw 0.22.3
a été reconstruit uniquement pour son contrat CMake alors strict :
Debug `1b06405418154e741d7e3166f964cbf2181cc27115d4219d69b4945f18d246b4`,
Release `c4d4441cffd91267f56e5db5acbf273bd643e0d43f3fc3576c8900cc41251a43`.
Les tests CMake/OELF D/R et la liaison Kodi Debug passent (#943).
Le [nouveau contrat additif](sdk-llvm22.md#-évolution-additive-et-fournisseurs-613)
évite cette reconstruction lorsque les mêmes archives sont compatibles.

## 🗺️ LERC statique 4.3.1 — compression raster numérique

Source [officielle](../toolchain/lerc.lock.json) fixée au commit du tag v4.3.1 (signature du commit vérifiée API et SHA-256 de l'archive), Apache-2.0 LICENSE et NOTICE conservés. API C, implémentation C++17 statique PIC, sans autre bibliothèque codec. SDK 1bec123 est l’origine historique, pas un verrou de construction ; le SDK cible réellement sélectionné est vérifié avant et après puis attesté dans le paquet.

```bash
toolchain/build-lerc.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-lerc.sh "$MODE" "$OUT"
toolchain/test-lerc.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
```

PC `Lerc` 4.3.1, CMake `Lerc::Lerc` CONFIG EXACT avec contrôle de profil, y compris un projet C seul. La fermeture expose explicitement le runtime C++ de l'ABI correspondante : libstdc++ hôte, libc++/libc++abi du SDK en cible (traces exactes vérifiées et aucune libstdc++ cible), plus math. Aucun substitut hôte. Hôte : raster U16 RGB 32×24 avec masque, valeurs valides et masque bit à bit (1054 octets) ; deux bandes flottantes, bornes par bande et erreur max 0,009872 ≤ 0,01 (1712 octets). C/C++/CMake 3/3 par profil, puis relocalisé et permanent ; six OELF D/R par phase, segments et section dynamique contrôlés, mauvais profil refusé. Pas d'exécution cible ni promesse de performance.

Identité historique `ps4-kit-lerc/14b75368dc81e7b2ac66567fc6783bde186ce640/{host,debug,release}`, désormais relocalisée sous `active/{host,debug,release}` (#824), 10 fichiers par profil ; manifestes H `da310c8f6f5894395d770b91ba5d0b778ca9033657ee3222aa4e2bebe7a731dc`, D `bb9d89bd4f8902f69c2d0e7976f2a24b43bbf51fde5a56cc093daf5e5f4ed430`, R `5111cf56c17420b2d086840ea07fed691aadf227678958499358193d8a3b31c1`. Aucun ancien paquet modifié ; intégration dans un profil TIFF enrichi séparée.

🟢 01/01/2027 : avec SDK a4412f8 (manifeste 01796ba0), trois nouvelles
constructions H/D/R et témoins C/C++/CMake réussis. L'archive officielle
de 4 059 649 octets vérifiée SHA-256 (5a7152f6) a été conservée une fois.
Manifestes H b1a7feea, D 19094346, R 39933781 ; marqueur SDK absent en
hôte, exact D/R. Runtime libc++/libc++abi du SDK réellement lié et
libstdc++ hôte absent en cible. Trois inventaires actifs inchangés,
stage temporaire retiré ; --elf-only vérifie le lien sans conversion.
Aucun test PS4.

## 📦 Libdeflate statique 1.27

Le [verrou](../toolchain/libdeflate.lock.json) fixe l'archive officielle par digest publié et tag vérifié via API, notice MIT. SDK 1bec123 est l'origine historique : une nouvelle construction vérifie le SDK sélectionné avant et après compilation et inscrit son manifeste dans le paquet cible, sans figer ce choix dans le verrou source. Profil statique PIC, compression/décompression raw DEFLATE, zlib et gzip, dispatch SIMD amont ; aucun programme gzip cible, aucune substitution de zlib SDK. Les bibliothèques peuvent coexister sans doublon de symboles.

```bash
toolchain/build-libdeflate.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-libdeflate.sh "$MODE" "$OUT"
toolchain/test-libdeflate.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
toolchain/test-libdeflate-zlib.sh "$MODE" "$SDK" "$OUT/prefix" "$ZLIB" "$CREATE_FSELF"
```

PC libdeflate 1.27 et CMake libdeflate::libdeflate_static CONFIG EXACT ; racine fermée et contrôle profil. Hôte : 4096 octets synthétiques, trois formats et niveaux 0/1/6/12, 12 décompressions exactes, checksums CRC32/Adler32 ; interopération avec zlib1.4 exacte dans les deux sens (65 octets compressés dans chaque sens), checksums identiques. H/D/R C/C++/CMake plus coexistence zlib 4/4 par profil, depuis construction, déplacement et préfixe permanent ; 8 OELF D/R par phase, mauvais profil refusé. Exécution et performances sur PS4 inconnues.

Identité historique `ps4-kit-libdeflate/7704d0f92788d6188860d218d3d44fba4ae923de/{host,debug,release}`, désormais relocalisée sous `active/{host,debug,release}` (#824), 11 fichiers par profil ; manifestes H `f96ab239b5aa0513c2a16e823e365ca9b8afaab8ac535b8e5481b5ca70a070a8`, D `db3f021317983423c5883cae2d7942db3b80a5f2eb49b037356a0c92de4d1220`, R `aca671dbf765f8e436d3817e02313f863cd383c251db342df370977f2285c2ab`. Hôte zlib1.4 permanent et SDK cible exacts imposés uniquement au témoin interopération, pas de dépendance de libdeflate elle-même. Aucun SDK actif modifié, aucun test PS4 réel.

🟢 01/01/2027 : avec SDK 3858252 (manifeste 63e02c8f), trois nouvelles
constructions H/D/R et témoins C/C++/CMake réussis. L'archive officielle
de 241 525 octets a été vérifiée SHA-256 (fd87458f) et conservée une fois.
Manifestes H 6aee19d8, D 82047025, R 029d6eaa ; marqueur SDK absent en
hôte, exact en D/R. Les trois inventaires actifs sont restés inchangés ;
le stage temporaire a été retiré. Le témoin cible accepte --elf-only
pour vérifier la liaison sans conversion du binaire. Aucun test PS4.

## 📦 LZ4 statique 1.12.0

Fournisseur générique BSD2, archive officielle et provenance Sigstore/SLSA vérifiées. Profil statique monothread stable amont ; multithread expérimental non activé, aucun CLI. ABI v1.x conservée, utiliser `LZ4_decompress_safe` et API frame avec checksums ; ne pas choisir les anciennes API fast non bornées. Nouvelle version corrige notamment la compatibilité des marges in-place : recompiler les consommateurs de ces macros avec les en-têtes épinglés.

```bash
./toolchain/build-lz4.sh "$MODE" "$SDK" "$ARCHIVE" "$OUTPUT"
./toolchain/test-lz4.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig" pkg-config --static --cflags --libs liblz4
```

CMake : `find_package(lz4 1.12.0 EXACT CONFIG REQUIRED PATHS "${LZ4_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` et `LZ4::lz4`. Cible statique exacte et garde de profil. Hôte C/C++/CMake 3/3 deux fois, blocs/HC/dictionnaire et frames liées avec checksums : 140000 octets synthétiques → 2319, décompression exacte. H/D/R RC0 ; six OELF D/R puis six depuis préfixes relocalisés et table dynamique #442, aucune collision de symbole fort avec libarchive #454 et xxHash déjà préfixé par amont. 15 fichiers attestés chacun, SDK 5b55519, recette 9ba81d4. Aucun test PS4 réel ni mesure de performance console.

🟢 #838 : paquets H/D/R promus à l'identique au chemin stable `ps4-kit-lz4/active/<mode>` (48 fichiers, manifestes inclus, 3 579 856 octets). Qualification C/C++/CMake 9/9 avec SDK actif et LLVM 23.1.8, six OELF inspectés, aucune reconstruction du fournisseur. `./ps4-kit info "$SDK" --provider lz4 --cmake-args debug` ou `--pkg-config-args debug` produit les chemins qualifiés ; le verrou de preuve distingue le SDK de liaison de l'identité historique de fabrication. Anciennes références de compatibilité résolues par manifeste, sans faux retag. Aucun test matériel.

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

Hôte C/C++/CMake 3/3 deux fois, tous les témoins historiques plus tar.lz4 mémoire de 173 octets et tar original indépendant compressé avec LZ4F et checksums : fichier temporaire explicite, octets exacts et EOF. Core ancien revalidé 3/3 H sans mutation. D/R six OELF et six après relocation, liaison des huit archives exactes et table dynamique #442, aucun lancement de processus. 65 fichiers attestés chacun, recette edd90d0, SDK5b55519. Les deux profils libarchive et LZ4 fournisseur sont compatibles avec SDK1bec123 uniquement par le [verrou de compatibilité #518](sdk-llvm22.md#-compatibilité-bornée-du-correctif-wchar), sans modifier les identités historiques. Aucun test PS4 réel, ni extraction utilisateur, ni performance cible revendiquée.

**Fermeture Kit active (#840).** Les empreintes de bzip2, Expat, OpenSSL et zlib
ont changé depuis le paquet historique ; celui-ci n'est pas réétiqueté.
Le profil LZ4 est reconstruit avec les recettes et sources verrouillées,
sans modifier le profil core historique. H/D/R C/C++/CMake 9/9, six OELF
cible inspectés, tar, gzip, bzip2, xz, zstd, ZIP, XAR et TAR.LZ4 originaux
en lecture sur hôte : PASS. Les profils hôte bzip2/Expat, absents sur le
poste, sont reconstruits et vérifiés séparément ; l'opération
`promote-provider.py --append-host` les ajoute atomiquement sans remplacer
les profils D/R existants. La promotion du paquet LibArchive LZ4 intervient
après fusion du [verrou de qualification](../toolchain/libarchive-lz4-active-providers.json).
Sélection avec `./ps4-kit info "$SDK" --provider libarchive-lz4 --cmake-args debug`
ou `--pkg-config-args debug` : six fournisseurs attestés plus zlib intégré.
N'utiliser qu'un profil LibArchive par application. Aucun résultat matériel
ni budget général de mémoire 7z revendiqué (#559).

**CPIO (#850).** Le [témoin](../toolchain/test-libarchive.c) vérifie les
formats CPIO newc (304 octets) et odc POSIX (228 octets) par écriture/lecture
mémoire, ainsi qu'un newc de 304 octets construit séparément (en-tête ASCII,
alignement, entrée de fin). Le format détecté, le nom, le type, la taille,
les octets et EOF sont contrôlés. Hôte C/C++/CMake 3/3 le 31/12/2026 ;
six OELF Debug/Release liés et inspectés contre la fermeture LZ4 active,
sans reconstruction de bibliothèque. Les anciens témoins tar, ZIP, XAR
et filtres restent réussis. Pas d'extraction dans le système de fichiers,
de test PS4 ou de qualification 7z déduite.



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

🟢 **Préfixes actifs H/D/R (#828).** FriBidi 1.0.18 (102 fichiers,
1 002 041 octets) et libunibreak 8.0.1 (45 fichiers, 617 255 octets)
ont été déplacés à l'identique vers `ps4-kit-fribidi/active/<mode>`
et `ps4-kit-libunibreak/active/<mode>`. Les quatre identités D/R
du [verrou wchar](../toolchain/wchar-sdk-compatibility.json) demeurent
valides ; aucune recompilation des bibliothèques. Les deux manifestes
hôte déplacés sont respectivement
`66d252306a0eba54961b8dde205695adcab60388dc8f4446e3cb8d612555f1ca`
et `82c097e75d6c7fcc4cbd209a33bf0ee870b3d8401e44a9719f709e2e2ef83bd1`.
Six témoins exécutés sur hôte (hébreu/arabe/latin, segmentation
UTF-8/16/32, CJK et emoji ZWJ) et douze ELF D/R liés et contrôlés
après promotion. ⚪ Pas de validation PS4.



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

Le [backend opt-in](../toolchain/crossguid-0.2.3-getrandom.patch) est compilé avec `GUID_GETRANDOM` : un appel `getrandom(buffer, 16, 0)`, retour **exactement 16 octets** obligatoire, bits version 4 et variante RFC. En cas d'échec, `xg::newGuid()` lève `std::system_error` (errno d'un retour -1 conservé s'il est renseigné, EIO pour longueur inattendue ou errno absent), sans UUID ni reprise silencieuse. L'API amont ne porte pas de statut et n'est pas noexcept. Aucune valeur UUID réellement tirée n'est journalisée. Le backend ne fournit pas de symbole getrandom : le runtime du consommateur doit résoudre cette primitive, sans affaiblir sa politique d'entropie. Aucun libuuid cible ; hôte et cible utilisent le même backend explicite, autres backends amont inchangés hors activation.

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

Qualification H/D/R du backend getrandom [#577/#578](https://github.com/Nabouna32/PS4-Kit/pull/578) contre SDK c9cef58 : trois liens hôte C++17/C++20/CMake, chacun 1024 UUID v4 (format, variante, aller-retour, unicité observée ; pas une mesure de qualité d'entropie), six retours ordinaires simulés (EIO, ENOSYS, EINTR, errno absent, lecture courte, zéro) refusés sans UUID et un seul appel. 23 symboles publics T identiques à chaque profil du paquet précédent, en-tête inchangé. Six OELF D/R conformes (table dynamique), puis six après relocation, hôte répété. H/D/R 9/9 RC0, cinq refus CMake contrôlés. Archive référence getrandom, aucune dépendance getentropy/libuuid. Paquets immuables recette `5c1500c57096562e0a8952d961f040b849a9d9dd`, SDK c9cef58 manifeste `3c7613403c28191cb3048b694ef16b672512e534385aa51474cf69486c1eeac9`. Manifestes H `8adcf54daf5a4787371a1aea6dbf065b1731bcce0f84e074c92e5d7d603006de`, D `e040263ff86a5d79fee35daf90d629cc00adc9ce9701ebbda82a33442fed4f24` et R `f9fdd2e0da37783815ef06c1242c71c070bae3ab13848eb7d088c2bbac523291`. En-tête SHA-256 `9d1bd58aa7e5a65d9f868d396a4af9051ed2b809f6f9b5329cb6964a71fdf05d`. Pas de promotion SDK, ni de test PS4 réel : le lien ne garantit pas la disponibilité de l'entropie matérielle.

**Historique, non consommé par la recette actuelle :** la [qualification getentropy #563](https://github.com/Nabouna32/PS4-Kit/pull/563) identifie le paquet `225e0929a25b72db714a2ee1283ac05fcf5d8675` conservé immuable (H/D/R c9cef58), avec les preuves exactes dans la révision [d621744](https://github.com/Nabouna32/PS4-Kit/blob/d621744e698c3e0e32dc8c59af201c0161c8dd29/docs/fournisseurs.md#-crossguid-statique-023--uuid-v4). Ne pas retaguer les artefacts : un consommateur doit choisir le nouveau manifeste et contrôler sa primitive runtime.

**Paquet actif LLVM 23.1.8 (30 décembre, SDK réseau 1813019).**
CrossGUID 0.2.3, tests C++17/C++20/CMake et OELF D/R réussis :
Debug `c557ec2f735665ee062c40eff3318f1775cef22ab65f1eff04ffaa95e6f98176`,
Release `acd8538eebc25228ef7c36509b138d3db32c57a0e17eeeb137a4f571afce1fea`.
Le consommateur Kodi Debug a été lié. Le [contrat additif](sdk-llvm22.md#-évolution-additive-et-fournisseurs-613)
permettra de conserver les anciennes archives sur un SDK compatible
lorsque la nouvelle configuration du fournisseur sera empaquetée.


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


## 🎵 Libmodplug 0.8.9.2 · décodage de modules tracker

Fournisseur facultatif [#919](https://github.com/Nabouna32/PS4-Kit/issues/919), [commit officiel e1930a2](https://github.com/Konstanty/libmodplug/commit/e1930a2f23607ae1af0ed2362bcc9e49293e2fc7), 17 corrections de robustesse après le tag v0.8.9.2. Le [verrou source](../toolchain/libmodplug.lock.json) atteste les 56 blobs de l’archive contre l’arbre Git non tronqué ; fichiers source/documentation uniquement, aucune musique ni fixture amont. COPYING déclare le domaine public, AUTHORS conservé. Pas de promesse de sûreté face à tout média non fiable.

La compilation native hôte ne lit plus le manifeste du SDK cible : l’archive source et la licence restent vérifiées. La compilation cible conserve son contrôle SDK. Témoin hôte : construction complète de l’archive statique sans SDK présent (35 actions Ninja), inventaire SHA-256 valide ; le mode Debug cible refuse toujours l’absence du SDK.

`ps4-kit port libmodplug --ensure --sdk <SDK standard qualifié> --archive <archive> --output <famille>/candidate` fait désormais gagner les essais de reconstruction : les mêmes entrées et les artefacts vérifiés sont réutilisés ; une modification de recette provoque une reconstruction dans un chemin temporaire, avec remplacement atomique uniquement de son propre candidat vérifié après succès. Un candidat promu et inchangé est réutilisé. Un échec conserve le précédent ; aucun candidat inconnu ni rollback n’est effacé. Pour cURL 8.22 et FFmpeg riche, le cache compare désormais les entrées de compilation et la fermeture réellement vérifiées au lieu de reconstruire sur le seul changement de SHA du SDK. La transition statique vérifie les sources et les en-têtes pertinents d’après le reçu et les manifestes historiques, en conservant la provenance du paquet ; une nouvelle liaison consommatrice reste requise. Une vraie modification des entrées exige une reconstruction, et la fermeture FFmpeg de construction doit rester cohérente. Aucune promotion implicite. Une sauvegarde de promotion existante interdit uniquement son remplacement : la commande --ensure peut réutiliser le fournisseur actif attesté sans modifier la sauvegarde. Test réel 01/01 : après promotion du Kit 154e33ad (2 955 fichiers identiques au 5db8c3d), cURL 8.22 et FFmpeg riche D/R retournent REUSED_ACTIVE via la commande publique, sans compilation ni mutation d’archives. LibModPlug suit également le SDK effectif : le verrou source conserve son origine, le cache reprend l’inventaire publié si la recette et les entrées pertinentes sont identiques, et une nouvelle construction enregistre le SHA réel du SDK utilisé. Le témoin Codeload vérifie le commit et les octets de l’archive locale (aucun téléchargement). Test 01/01 : sélection CMake et commande publique --ensure réussies sur 154e33ad, archive du fournisseur 8bf362e conservée et nouvelle liaison C Debug/Release réussie. Aucun essai console. Tests du cache sur hôte C réel, pas une compilation PS4.

| Accès | Sélection |
|---|---|
| CMake | `find_package(ModPlug 0.8.9.2 EXACT CONFIG REQUIRED)` ; `ModPlug::modplug` |
| pkg-config | `pkg-config --static --cflags --libs libmodplug` |

La [recette](../toolchain/build-libmodplug.sh) utilise le projet CMake amont, archive statique, C++11 pour le code historique (LLVM 23.1.8) ; la cible relocalisée déclare le lien C++ et libm. Le PC cible utilise libc++/libc++abi du Kit, pas libstdc++ Linux ; le PC hôte reste distinct. Aucun changement de SDK global ni de profils FFmpeg des applications.

### 🧪 Qualification

[H/D/R](../toolchain/qualify-libmodplug.py) : test C et C++ CMake et lien C pkg-config dans les trois profils. Hôte : MOD original d’une seule pattern vide, huit octets de sample zéro à volume nul, aucune note ; titre, durée positive, 2 048 valeurs PCM nulles, retour au début et refus d’une entrée de trois octets. Le loader exige au moins six octets avant le sample (détection ADPCM), d’où huit octets synthétiques. Aucun son musical généré ou joué. Liens Orbis D/R : 🟢 ; exécution sur console et intégration dans une application : ⚪.

| Profil candidat | SHA-256 du manifeste |
|---|---|
| Debug | `a6c63c8bd08e09f7b681b73bf45895d68732cea3eeffd737f50da5ed51f0661e` |
| Release | `0d2d1ded5e6b04750903ffb771abd22f0a05da1f572f02ce1e80d40eab1cb0cb` |

13 fichiers attestés par profil, archive Debug 2,5 Mio, Release 584 Kio. [Identités de promotion](../toolchain/libmodplug-active.lock.json) ; le fournisseur est actif sous `~/dev/toolchains/ps4-kit-libmodplug/active/{debug,release}` après promotion contrôlée (28 fichiers, SDK global inchangé). Les commandes `ps4-kit source libmodplug` et `ps4-kit port libmodplug` reprennent le verrou et le garde communs ; `ps4-kit info --provider libmodplug --cmake-args debug` et `--pkg-config-args release` sélectionnent les profils actifs. Le profil hôte ne reste pas stocké. Libopenmpt et la qualification de ses sources (#558) demeurent distincts.


## 📦 LibMPQ 0.9.2 — archives

Fournisseur facultatif [#999](https://github.com/Nabouna32/PS4-Kit/issues/999),
[release officielle v0.9.2](https://github.com/mbroemme/libmpq/releases/tag/v0.9.2).
Le [verrou source](../toolchain/libmpq.lock.json) fixe l'archive et les notices ;
LGPL-2.1-or-later selon le dossier amont RELICENSING.md et les en-têtes des sources.
Les notices de tiers restent dans l'archive source originale ; aucune source
ni archive de jeu n'est intégrée au dépôt. La redistribution d'une application
liée statiquement doit respecter les termes LGPL applicables, notamment fournir
les éléments nécessaires à une nouvelle liaison et les notices. Ce port ne
qualifie pas l'accès à des contenus protégés.

| Usage | Interface |
|---|---|
| Source | `ps4-kit source libmpq --archive <archive> [--download]` |
| Candidat | `ps4-kit port libmpq --sdk <SDK> --archive <archive> --output <nouveau-dossier>` |
| CMake | `find_package(LibMPQ 0.9.2 EXACT CONFIG REQUIRED)` · `LibMPQ::LibMPQ` |
| pkg-config | `pkg-config --static --cflags --libs libmpq` |

La recette compile l'amont inchangé avec LLVM 23.1.8 et réutilise zlib 1.4,
bzip2 1.0.8 et liblzma 5.8.5 existants. La fermeture est résolue via
`ps4-kit info <SDK> --provider libmpq --cmake-args debug` ou
`--pkg-config-args release` après installation du candidat. Le SDK reste
indépendant du fournisseur facultatif. Pour CMake, les racines bzip2,
liblzma et zlib sont exposées par la même commande. Les métadonnées sont
relocalisables ; aucune reconstruction sur un changement de chemin seul.
Une transition SDK conserve l'origine réelle et réutilise le contrôle
commun des entrées statiques, avec liaison consommatrice si nécessaire.

| Vérification | État |
|---|---|
| Hôte C/C++ | 🟢 Création et relecture d'une archive originale compressée, 6 000 octets exacts ; refus d’un fichier absent et d’une archive tronquée à trois octets |
| Orbis Debug/Release | 🟢 Compilation statique, liens C et C++ |
| CMake et pkg-config H/D/R | 🟢 Liens depuis préfixe relocalisé ; refus d'une racine zlib absente |
| Exécution PS4 réelle | ⚪ Non réalisée |

Candidats vérifiés sur le SDK 2f12b21, manifeste
`349709ce60a344d541e7fc49bf3794c8a5ace8065ac31505ce420a4c4aa10866`.
Manifestes des profils : Debug
`48f98cfa0be2e7fffd650ae4adf8caa826d48aadf86457f3ebd9684bb9cbcb53` ;
Release `1990341e16762999660916f5548b613674388f1ba8b3b3d922f31df750ed9341`.
Les archives sont strictement identiques aux premiers essais H/D/R.
Le [témoin](../toolchain/test-libmpq.c) est synthétique et non protégé ;
aucune application Kodi ou VLC n'a besoin de cette dépendance pour fonctionner.
