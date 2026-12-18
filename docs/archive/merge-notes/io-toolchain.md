# Notes de fusion — couche fichiers/réseau et toolchain

> Version : 1.0 | Dernière mise à jour : 2026-12-18 13:44 (Europe/Paris)

Fusion des copies des 12 portages le 2026-10-25. Aucun portage source n'a été modifié.

## ⚙️ Runtime (\`runtime/\`)

### \`ps4_net.cpp\` — résolution des noms via libSceNet

| Variante | Portages | Contenu |
|---|---|---|
| 99 lignes | CEMUPS4, Resonance, rcps3, xemu-ps4 | \`__wrap_getaddrinfo\` et \`__wrap_gethostbyname\` (appelle \`__real_gethostbyname\` avec l'adresse numérique). |
| 125 lignes | March33 | Retrait de AI_ADDRCONFIG/AI_V4MAPPED des hints et définition directe de \`gethostbyname\`. |
| 125 lignes | Conker = Vita3K, SMW = SSBU | Identique à March33 ; seuls le nom du pool et les préfixes des commentaires diffèrent. |

La version du kit reprend la variante 125 lignes et ajoute :
- **Cache des réponses** : 32 noms, 60 s pour une réponse positive et 5 s pour un échec. Le contrôle d'accessibilité netfs et les boucles de reconnexion redemandaient toujours le même nom ; un nom introuvable coûtait deux attentes de 5 s à chaque fois.
- **\`localhost\`** renvoie directement 127.0.0.1, sans resolver (musl cherche dans un \`/etc/hosts\` absent de la PS4).
- \`gethostbyname\` est défini directement (M33 : les imports de libc.a demandaient un symbole absent des modules console et create-fself refusait la liaison). Un \`__wrap_gethostbyname\` existe aussi sur la même recherche interne pour les builds qui passent encore \`--wrap=gethostbyname\` (CMake de Crema). Les deux fonctions ne s'appellent pas par leur symbole : avec ce wrapper, l'appel reviendrait sur lui-même.
- API publique \`ps4_net_resolve\` / \`ps4_net_forget\` dans \`ps4_kit_io.h\`.
- Nom du pool : \`ps4kit-dns\` (auparavant crema-/v3k-/m33-/smw-dns).
- La trace de démarrage passe par une définition faible par défaut, sans effet, et non par une référence faible (voir « Symboles faibles »).

### \`ps4_netfs.cpp\` — partages SMB/NFS sous \`/net\` (Crema)

Les sept copies (CEMUPS4, Conker, March33, Resonance, SMW, SSBU, Vita3K) étaient identiques (MD5 \`f1fb3325\`). Modifications du kit :
- **Lecture anticipée séquentielle :** un défaut sur le bloc suivant les derniers blocs récupérés demande 2 puis 4 blocs (1 Mio) en une requête ; chaque bloc supplémentaire rejoint le cache séparément. Un défaut aléatoire repart à un bloc. La lecture d'une image disque en petits morceaux coûtait auparavant un aller-retour serveur par 256 Kio. L'état est conservé dans le fichier et protégé par le verrou du montage (\`pread\` ne prend pas le verrou du fichier).
- \`keepBlock\` remplace une copie existante du même bloc au lieu d'ajouter un doublon (deux threads manquant simultanément le même bloc remplissaient deux slots).
- **Options de build** \`PS4_KIT_NETFS_SMB2=0\` / \`PS4_KIT_NETFS_NFS=0\` retirent un protocole et sa bibliothèque. Monter une adresse de ce protocole échoue avec « SMB/NFS isn't in this build » dans le statut du menu. Tout le fichier reste optionnel via \`PS4_KIT_NETFS\` de \`ps4-kit.cmake\`.
- \`stat\` n'est plus wrappé ici : \`ps4_fileat.cpp\` possède tous les wrappers de chemins et appelle le hook \`ps4_netfs_stat\` pour les chemins \`/net\` (déjà absolus et normalisés).
- \`ps4_netfs_mount\` refuse un nom NULL/vide ou contenant \`/\` (utilisé comme clé de map et composant de chemin).
- Définition faible par défaut de la trace de démarrage.

**Bibliothèques :** \`libsmb2.a\` et \`libnfs.a\` (Ronnie Sahlberg, LGPL-2.1), en-têtes \`<smb2/smb2.h>\`, \`<smb2/libsmb2.h>\`, \`<nfsc/libnfs.h>\` dans \`$PS4_SYSROOT/include\`, archives dans \`$PS4_SYSROOT/lib\`.
- CEMUPS4 \`scripts/build-deps.sh\` (\`build_libsmb2\`, \`build_libnfs\`) : libsmb2 v6.0.0 et libnfs 8.0.0. Patches libsmb2 importants : suppression du \`CMAKE_C_FLAGS\` propre à la branche PS4 ; laisser \`__bswapNN\` intact pour OpenOrbis ; **renommer les fonctions AES libsmb2** en \`smb2_AES128_*\`. Cemu possède une variable \`AES128_ECB_encrypt\` et la signature SMB3 sautait dans des données après connexion. Toute application possédant ses propres symboles AES doit faire ce renommage.
- Resonance \`scripts/build-netfs.sh\` : clones Git (commits dans \`patches/BASE.txt\`), \`-DENABLE_LIBKRB5=OFF -DENABLE_GSSAPI=OFF\`, correction bswap via définitions \`-D\`.
- Conker et SSBU lient les deux archives dans CMake ; le sysroot HENkaku (\`~/vita3k-build/sysroot\`, base du seed du kit) les possède déjà.
- Recommandation historique : intégrer les deux fonctions de build CEMUPS4 (avec renommage AES) au script de dépendances du kit.

### \`ps4_fileat.cpp\` — fonctions *at, chemins et répertoire courant

Les copies Conker et Vita3K étaient identiques (MD5 \`85c4cb73\`). Modifications du kit :
- **Fonctions *at supplémentaires :** \`mkdirat\`, \`renameat\`, \`faccessat\`, \`readlinkat\` (stubs ENOSYS dans libc.a OpenOrbis, identifiés par scan du motif des stubs comme dans \`trim-libc.py\` de xemu), ainsi que \`fstatvfs\`.
- **Wrappers déplacés ici :** \`open\`, \`close\` (forts ; remplacent les versions faibles de \`ps4_crashlog.cpp\` et appellent \`ps4_diag_note_open/close\`), \`stat\`, \`lstat\`, \`mkdir\`, \`rmdir\`, \`unlink\`, \`rename\`, \`access\`. Les chemins \`/net\` sont dirigés vers netfs (lecture seule : EROFS pour les modifications ; \`access\` répond à partir du stat netfs), les autres vers le noyau.
- **Tous les chemins transmis au noyau sont absolus et normalisés** (\`.\` et \`..\` supprimés par nom). Le noyau ne parcourt \`..\` qu'à travers les dossiers existants : les sauvegardes SSBU v00.25 sous \`dump/modules/../../save\` étaient perdues sur les consoles sans \`dump/modules\`. Les systèmes de fichiers PS4 n'ont pas de liens, le traitement par nom est donc exact. Chemin rapide : un chemin absolu sans \`/.\` ni \`//\` est transmis sans copie.
- **Répertoire courant :** \`getcwd\` et \`fchdir\` de libc sont des stubs ENOSYS (\`getcwd\` renvoie toujours NULL après désassemblage) ; le noyau refuse les noms relatifs même après \`chdir\` (SSBU v00.04). Les wrappers \`getcwd\`, \`chdir\`, \`fchdir\` conservent le répertoire courant dans cette couche (initialement \`/\` ; \`chdir\` appelle aussi le noyau). Tous les chemins relatifs sont résolus par rapport à ce répertoire. Avant, ils étaient toujours résolus par rapport à \`/\`.
- \`openat\` évite son \`fstat\` pour les ouvertures qui ne peuvent pas viser un répertoire (accès écriture ou \`O_CREAT\`) et pour \`O_DIRECTORY\`.
- API publique \`ps4_kit_tidy_path\`.
- Stubs faibles des hooks netfs (\`ps4_netfs_is_path/open/close/stat\`) et de \`ps4_diag_note_open/close\`, afin que le fichier puisse être lié sans \`ps4_netfs.cpp\` ni \`ps4_crashlog.cpp\`.

**Ordre de liaison requis :** \`stat\`, \`lstat\`, \`access\`, \`mkdir\`, \`rename\`, \`unlink\`, \`rmdir\`, \`chmod\`, \`utimes\`, \`chdir\`, \`open\`, \`close\`, \`_fstatfs\` doivent être liés à **libkernel** (\`-lkernel\` avant \`-lc\`, comme dans ps4.cmake et bin/ps4-cc). Le \`lstat\` de libc.a est celui de musl et appelle \`fstatat\` ; avec \`--wrap=fstatat\`, cela boucle via \`__wrap_fstatat\` → \`lstat\`. Même risque pour \`utime\`/\`futimesat\` de libc qui appellent \`utimensat\`.

### 📁 Limite d'environ 250 fichiers ouverts

La PS4 refuse de nouveaux fichiers lorsqu'environ 250 sont ouverts simultanément (le suivi \`open()/close()\` de \`ps4_crashlog.cpp\` liste les fichiers et leurs appelants). Un chargeur qui ouvre tout un ensemble au démarrage atteint cette limite même sans fuite.

Crema, 2026-11-16 : Cemu ouvrait au montage chaque fichier de contenu (\`.app\`) d'un titre Wii U au format téléchargé (title.tmd + fichiers .app). Breath of the Wild de base (126 fichiers) plus sa mise à jour (214) dépassait la limite et empêchait le montage de la mise à jour ; la même version décompressée (dossiers code/content/meta) fonctionnait. Correctif : ouvrir chaque fichier lors de sa première lecture et garder au maximum 48 fichiers ouverts par titre, en fermant le moins récemment lu (\`FSTDataSourceApp\` de Cemu sous \`__ORBIS__\`). Tout portage dont le chargeur ouvre d'un coup des archives fractionnées ou des fichiers par bloc doit appliquer la même stratégie.

Autre piège : \`/data\` est sensible à la casse sur PS4, et les outils de téléchargement avaient écrit les fichiers avec des hexadécimaux majuscules (\`0000000A.app\`) alors que Cemu demandait des minuscules. Le \`FileStream\` Unix de Cemu retombe silencieusement sur une recherche insensible à la casse ; \`std::filesystem\` ne le fait pas. Une vérification via \`std::filesystem\` déclarait donc les fichiers absents (Crema Lab v03.46). \`stat()\` fonctionne sur PS4. Faire une recherche insensible à la casse une fois par dossier, ou vérifier avec le même chemin que celui utilisé pour la lecture.

### 🔐 HTTPS et horloge console incorrecte

La date de la PS4 peut être fausse. Crema, 2026-11-19, sur PS4 Pro (Lab v03.52) : curl avec le bundle CA refusait GitHub avec « SSL certificate problem: certificate is not yet valid », car la date console précédait le début de validité du certificat. Sur une telle console, toute vérification de certificat par rapport à une CA échoue : mises à jour, téléchargements et serveurs propres à l'application.

- **Serveur propre à l'application :** épingler sa clé publique avec \`CURLOPT_PINNEDPUBLICKEY\` (\`sha256//<base64 du SHA-256 de la clé>\`), et \`CURLOPT_SSL_VERIFYPEER\` / \`CURLOPT_SSL_VERIFYHOST\` à 0. curl compare alors la clé sans vérifier les dates. Test PC : \`curl -k --pinnedpubkey\` accepte la clé du serveur et refuse une autre clé (code 90). Le plan Crema Network figure dans \`server/DESIGN.md\` de CEMUPS4.
- **HTTPS tiers (GitHub) :** si curl indique « not yet valid » ou « expired », demander au joueur de vérifier la date et l'heure de la PS4.

### \`ps4_modules.cpp\` — modules système avant main

Copies Conker, SSBU et Vita3K identiques (MD5 \`5b525086\`). Conservation des cinq modules (SystemService, UserService, VideoOut, AudioOut, Pad) dans un constructeur priorité 102. Généralisation :
- \`ps4_kit_load_module(id, name)\` charge un module ultérieurement et journalise les échecs dans la trace de démarrage.
- \`ps4_kit_extra_modules(size_t* count)\` est un hook optionnel de l'application (définition faible vide dans ps4_modules.cpp) pour charger d'autres modules avant main.

### \`ps4_bsd.c\` — getpagesizes (rcps3 uniquement)

Considéré générique : fonction de libc FreeBSD absente de libkernel/musl, tailles de pages 16 Kio et 2 Mio propres à la PS4, sans état. Sa déclaration a été ajoutée au \`sys/mman.h\` de \`prepare-sysroot.sh\` (rcps3 le faisait dans \`rpcs3-overlay.sh\`). Il faut ajouter \`runtime/ps4_bsd.c\` à la liste de sources de \`ps4-kit.cmake\`.

### \`ps4_kit_io.h\`

API publique : \`ps4_net_resolve\`, \`ps4_net_forget\`, \`ps4_netfs_mount\`, \`ps4_netfs_check\`, \`ps4_netfs_forget\`, hooks \`ps4_netfs_is_path/open/close/stat\`, \`ps4_fileat_opened/closed\`, \`ps4_kit_tidy_path\`, \`ps4_kit_load_module\`, \`ps4_kit_extra_modules\`.

### 🔗 Symboles faibles

Une **référence** faible non définie devient un import dynamique ; create-fself refuse alors l'eboot (« missing module for symbol (ps4_boot_trace) », observé lors du test de liaison de cette fusion). Ces fichiers utilisent donc des **définitions faibles par défaut** (\`ps4_boot_trace\`, hooks netfs, \`ps4_diag_note_*\`, \`ps4_kit_extra_modules\`) qu'une définition forte remplace.

À noter pour \`ps4_runtime.cpp\` : il déclare \`ps4_boot_trace\` comme référence faible ; cela fonctionne tant que \`ps4_crashlog.cpp\` est toujours lié, sinon le même échec apparaît. Cela suppose que le runtime est une bibliothèque OBJECT (comme dans \`ps4-kit.cmake\`) : depuis une archive statique, les définitions faibles par défaut pourraient satisfaire les références et empêcher l'extraction des vrais fichiers.

## 🧷 Wrappers \`__wrap_\` définis par les fichiers runtime

Chaque wrapper doit avoir son \`--wrap=\` correspondant au lien de l'application ; chaque \`--wrap=\` ci-dessous doit être transmis lorsque son fichier est lié, car les fichiers référencent \`__real_<fn>\`, qui reste indéfini sans ce drapeau.

| Fichier | Wrappers |
|---|---|
| \`ps4_net.cpp\` | \`getaddrinfo\` ; \`gethostbyname\` défini directement (\`__wrap_gethostbyname\` seulement pour les builds passant encore ce drapeau : ne pas l'ajouter). |
| \`ps4_netfs.cpp\` | \`read\`, \`_read\`, \`readv\`, \`_readv\`, \`pread\`, \`lseek\`, \`fstat\`, \`getdents\`. |
| \`ps4_fileat.cpp\` | \`open\`, \`close\`, \`stat\`, \`lstat\`, \`mkdir\`, \`rmdir\`, \`unlink\`, \`rename\`, \`access\`, \`getcwd\`, \`chdir\`, \`fchdir\`, \`fstatat\`, \`openat\`, \`unlinkat\`, \`mkdirat\`, \`renameat\`, \`faccessat\`, \`readlinkat\`, \`fchmodat\`, \`utimensat\`, \`realpath\`, \`readlink\`, \`statvfs\`, \`fstatvfs\`. |

Modifications nécessaires aux listes de \`ps4-kit.cmake\` (non effectuées dans cette fusion) :
- \`PS4_KIT_APP_WRAPS\` (toujours) : ajouter \`stat lstat mkdir rmdir unlink rename access getcwd chdir fchdir mkdirat renameat faccessat readlinkat fstatvfs\`.
- Liste netfs uniquement : retirer \`stat\` (désormais dans fileat, toujours présent).
- \`getaddrinfo\` est dans la liste process-wide, mais \`__wrap_getaddrinfo\` n'existe que dans les objets runtime de l'application : un programme de test CMake appelant getaddrinfo échouerait au lien. Le déplacer vers la liste app-only est plus sûr.
- Sources : ajouter \`runtime/ps4_bsd.c\`. Bibliothèques si \`PS4_KIT_NETFS\` : \`$PS4_SYSROOT/lib/libnfs.a\` et \`$PS4_SYSROOT/lib/libsmb2.a\`. \`ps4_net.cpp\` et \`ps4_modules.cpp\` nécessitent \`-lSceNet -lSceSysmodule\` (déjà ajoutés par ps4-deps.cmake).

Vérification historique : tous les fichiers compilent avec Clang 21 / libc++ 21 (\`-Wall -Wextra\` sans avertissement, netfs dans les quatre combinaisons d'options) ; un programme de test liant les cinq fichiers, libsmb2/libnfs et tous les wrappers ci-dessus est accepté par le linker et create-fself.

## 🧰 Toolchain (\`toolchain/\`)

| Fichier | Origine | Modifications du kit |
|---|---|---|
| \`prepare-sysroot.sh\` | Identique dans 10 portages | Installe à la fin le \`libc-overlay/\` versionné (auparavant \`scripts/install-overlay.sh\` dans CEMUPS4/rpcs3, omis dans l'arbre DolphinPS4), puis exécute \`ucontext-overlay.sh\` ; ajoute \`getpagesizes\` dans \`sys/mman.h\`, génère directement le padding 0x30 dans \`bits/signal.h\) ; retire le \`sys/socket.h\` de deux lignes de DolphinPS4 (écrasé de toute façon par l'en-tête complet versionné, qui contient SO_NOSIGPIPE). Les MD5 des en-têtes générés correspondent aux sysroots des portages hors ces changements. |
| \`ucontext-overlay.sh\` | Conker/Vita3K (seul PSB diffère), partie ucontext de m33/smw/ssbu/rpcs3-overlay.sh | Tout nom de padding des portages est accepté comme déjà traité (chaque script ne connaissait que le sien, donc un sysroot seedé depuis un autre portage échouait à l'assertion : testé avec SSBU et DolphinPS4) ; PSB vient de env.sh, pas de chemin de build codé en dur ; fichier de contrôle via \`mktemp\`. |
| \`libc-overlay/\` | Cinq fichiers identiques dans neuf portages | Ajout de \`elf.h\) (rpcs3 : noms FreeBSD \`Elf*_Auxinfo\`), \`sys/event.h\` (xemu : kqueue/kevent dans libkernel), \`dirent.h\` (xemu : alias \`d_ino\` pour \`d_fileno\` PS4 ; kit retire \`_DIRENT_HAVE_D_OFF\` car pas de d_off et ajoute \`_DIRENT_HAVE_D_NAMLEN\`). |
| \`bin/ps4-cc\`, \`ps4-c++\` | Variante xemu | Seul \`-v\` seul indique la version (la sonde ABI CMake lie avec -v), \`-shared\` écrit un fichier vide ; hooks \`PS4_CRT1\`, \`PS4_APP_LDFLAGS\`, \`PS4_APP_LDFLAGS_END\`, \`PS4_RT_LIB\`, nouveau \`PS4_LINK_SCRIPT\) ; script de lien depuis \`toolchain/ps4-link.x\` (xemu le générait dans le sysroot). |
| \`ps4-link.x\` | Identique dans 10 portages | Ajoute les sections \`.data.*\`, \`.tdata.*\`, \`.tbss.*\` (correctif ps4-kit.cmake ; test : \`.tdata.t\` était orphelin près de .rodata avec l'ancien script, désormais dans \`.tls\`). Conserve aussi \`.fini_array\`/\`.ctors\` de PSChrome, absents du script généré par ps4-kit.cmake. |
| \`check-oelf.cmake\` | Variante SMW (\`$ENV{SMW_LLVM}/bin\`) | Indications généralisées vers \`$ENV{PS4_LLVM}/bin\`, \`$ENV{OPENORBIS}/bin\`, \`llvm-readelf-$ENV{CLANG_VER}\`, uniquement si définis ; testé sur OELF HENkaku v01.13. |
| \`patch-crt1.sh\` | Identique dans 12 portages | \`llvm-objcopy-\${CLANG_VER:-21}\` ; le \`ps4_crt1.S\` de ps4-kit.cmake le remplace. |
| \`build-libcxx.sh\` | Identique dans 10 portages | \`LLVM_VER\` surchargeable. |
| \`build-runtime.sh\`, \`runtime/ps4_malloc.c\` | Identiques dans 10 portages | Inchangés (nom \`libdolphinps4_rt.a\` conservé : ps4-deps.cmake et ps4-cc le référencent). |

Éléments spécifiques aux applications laissés de côté : déclaration \`closefrom\` de xemu et \`libps4compat.a\`/\`libresolv.a\`/\`trim-libc.py\`/\`make-link-script.py\` (runtime propre à xemu) ; \`SCM_CREDS\`/\`struct cmsgcred\` de xemu (GIO uniquement) ; \`SOCK_CLOEXEC\`/\`SOCK_NONBLOCK\` (le \`socket.h\` de PSChrome laisse volontairement \`SOCK_CLOEXEC\` indéfini : le noyau FreeBSD 9 refuse ces flags et un code qui ne réessaie pas sans eux perdrait ses sockets) ; \`-lSceNet\` et \`libps4compat.a\` de ps4-cc xemu (à passer via \`PS4_APP_LDFLAGS[_END]\`).

### Variables de \`env.sh\` utilisées par les scripts

Obligatoires : \`PSB\`, \`OPENORBIS\`, \`PS4_SYSROOT\`, \`PS4_TARGET\`, \`CLANG_VER\`, \`PS4_CC\`, \`PS4_CXX\`, \`PS4_AR\`, \`PS4_RANLIB\`, \`PS4_BASE_FLAGS\`, \`JOBS\`, \`need()\`. Toutes sont présentes dans le env.sh actuel du kit. \`PS4_LD\` et \`PS4_CXX_FLAGS\` ne sont pas utilisés par ces scripts (ps4-cc construit lui-même les options C++).

Optionnelles (lues dans l'environnement) : \`LLVM_VER\`, \`LLVM_LOCAL_SRC\` (build-libcxx.sh), \`PS4_LLVM\` (check-oelf.cmake), \`PS4_CRT1\`, \`PS4_APP_LDFLAGS\`, \`PS4_APP_LDFLAGS_END\`, \`PS4_RT_LIB\`, \`PS4_LINK_SCRIPT\` (bin/ps4-cc).

Pour le contrôle de compilation : \`$PS4_CXX_FLAGS\` doit précéder \`$PS4_BASE_FLAGS\) (en-têtes libc++ avant overlay C), sinon \`<cstddef>\` échoue.

## ❓ Questions ouvertes et risques

- **Changement de comportement des chemins relatifs :** après appel à \`chdir\`, les chemins relatifs sont résolus depuis le nouveau répertoire plutôt que depuis \`/\`. Un portage qui appelait chdir tout en comptant sur \`/\` change donc de comportement. Les chemins absolus contenant \`..\` sont normalisés avant transmission au noyau (corrige le cas SSBU) ; la différence avec POSIX concerne les dossiers intermédiaires inexistants, ce qui est intentionnel.
- **\`open()\` alloue maintenant** un \`std::string\` pour les chemins relatifs ou non normalisés ; les chemins absolus propres n'allouent pas. Un open depuis un handler de signal avec un tel chemin appellerait malloc. \`ps4_crashlog.cpp\` utilise \`__real_open\` pour ses propres fichiers.
- Lecture anticipée non testée sur matériel. Dans le pire cas, jusqu'à 768 Kio supplémentaires sont lus à la fin d'une séquence.
- Le cache d'échec DNS (5 s) signifie qu'une application qui réessaie juste après le retour du réseau peut subir encore un échec.
- \`getnameinfo\` sans \`NI_NUMERICHOST\` : musl tenterait DNS vers 127.0.0.1:53 (pas de resolv.conf) et attendrait ses timeouts. Non observé sur matériel, pas de wrapper.
- Wrappers manquants pour compléter la gestion des chemins relatifs/normalisés/net : \`chmod\`, \`utimes\`. Déjà couverts via \`open\` : \`opendir\` (musl appelle open) et \`fopen\`/\`std::ifstream\` (stdio OpenOrbis arrive à open ; netfs sert déjà std::ifstream ainsi).
- Le PT_LOAD data dupliqué de create-fself apparaissait au lien de test avec l'ancien et le nouveau ps4-link.x : il s'agit du bug create-fself connu dépendant de la taille, pas du changement de script ; check-oelf l'a détecté.
