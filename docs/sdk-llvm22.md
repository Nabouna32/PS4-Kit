# 🛠️ Produire un export PS4 Kit

> Version : 1.125 | Dernière mise à jour : 2027-01-02 12:22 (Europe/Paris)

Construire le SDK dans un dossier isolé puis contrôler sa compatibilité avant de le fournir à une application. Les recettes facultatives et leurs preuves détaillées sont maintenant dans le [catalogue des fournisseurs](fournisseurs.md) ; les anciennes ancres de ce guide sont conservées comme renvois.

> Le nom du fichier est historique pour préserver les liens existants. Le guide décrit le SDK actif et non LLVM 22.

## 🔧 LLVM 23.1.8 qualifié et consommé

[Chantier #294](https://github.com/Nabouna32/PS4-Kit/issues/294) clôturé : LLVM 23.1.8 est le compilateur de l'export actif et de Kodi.

- Les deux archives officielles LLVM 23.1.8 (sources et hôte Linux x64) sont verrouillées et vérifiées. `toolchain/install-llvm-host.py` installe uniquement les outils nécessaires, leurs ressources Clang et informations partagées, sous garde disque ; environ 870 Mio sur le poste, sans sudo.
- Le runtime candidat libc++, libc++abi et libunwind compile avec le wchar_t 16 bits. 82 objets ELF Orbis vérifiés, liaison C++ (chrono, exceptions, TLS, filesystem) réussie, unwind hôte validé, aucun autolink librt. Les identités exactes sont dans le [verrou de qualification](../toolchain/orbis-clock-runtime.lock.json), pas dans une copie de l'ancien résultat LLVM 22.
- Le nouveau Kit exporte la version LLVM depuis son verrou ; CMake et le pilote SDK la vérifient. Kodi conserve la norme C++20 de son upstream ; C++23/26 sont des modes distincts du compilateur et ne doivent pas être imposés au produit.
- Mesa native 26.0.8 qualifiée (44 scénarios hôte), zlib 1.4 reconstruite et export candidat vérifié (2938 fichiers, 19 archives Mesa, 121 Mio). Les contrôles ABI C/C++ et de sélection du compilateur passent. Kodi #912 a qualifié le consommateur Debug et son stage non installable. Le compilateur hôte LLVM 22 obsolète a été retiré du poste ; la bibliothèque système libllvm22 reste installée pour Mesa. Aucun test console ni publication à ce stade.

### 📌 Export réellement consommé

Contrôle du 30/12/2026 : le manifeste de l'export actif et le [verrou du consommateur Kodi](https://github.com/Nabouna32/Kodi-PS4/blob/b3d89ee08b48ec9c9832477743afcadbf1cd5799/toolchain/ps4-kit-orbis.lock.json) concordent sur Kit `18130193b2b641c16a3c2c5dcf303baec36ae74d`, LLVM 23.1.8 et SHA-256 du manifeste `a4a758181037cbda4879d33ed1b176eed3801970b466e4ee7390fd145492e3ad` (2940 fichiers). Le lot NetCtl #612 ajoute deux interfaces par rapport au candidat LLVM de référence ; [Kodi #944](https://github.com/Nabouna32/Kodi-PS4/pull/944) a adopté son identité exacte et qualifié sa liaison Debug. Le `main` du Kit peut contenir des changements ultérieurs non exportés : ne pas confondre son SHA, un export actif attesté et un résultat matériel.

## 🔐 Entropie système · #884

Le contrat historique du Kit remplit tout le tampon ou retourne une erreur. Le candidat conserve la source système `kern.arandom`, par tranches de 256 octets au maximum. Un retour nul donne EAGAIN ; une longueur excessive donne EOVERFLOW ; les erreurs natives ne sont pas masquées. Le repli sur le périphérique caractère système n'est tenté qu'en cas d'indisponibilité de la source primaire ou EAGAIN en mode bloquant. Il refuse les chemins symboliques (l'alias BSD connu est essayé via le chemin fixe /dev/random), vérifie le type de fichier, les retours read et close. Aucun générateur artificiel.

`getentropy` : maximum 256 octets, EIO au-delà ; tampon nul avec longueur positive EFAULT. `getrandom` : longueur représentable par ssize_t et seuls GRND_NONBLOCK / GRND_RANDOM admis. Le mode non bloquant est appliqué au périphérique de repli ; le comportement réel du sysctl Orbis en absence d'entropie et la distinction GRND_RANDOM restent **non qualifiés**. Ne pas promettre une absence de blocage. Références de comparaison : [FreeBSD getrandom(2)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+12.4-RELEASE&query=getrandom&sektion=2), [évolution du sysctl FreeBSD](https://cgit.freebsd.org/src/commit/sys/kern/kern_mib.c?id=13774e82285e8d5eb3afeff63760725f747f8581) ; elles ne constituent pas une preuve du comportement Orbis.

| Vérification | Debug | Release |
|---|---|---|
| 🟢 Hôte UBSan (source exacte) | O0 PASS | O2 PASS |
| 🟢 Cœur Orbis : symboles externes définis inchangés | 100 | 92 |
| 🟢 Import ajouté uniquement | fstat | fstat |
| 🟢 Liaison Orbis avec Sodium, CrossGUID, Libevent, CPython | 4/4 | 4/4 |
| ⚪ Exécution PS4 / promotion du SDK | non | non |

Cœur candidat SHA-256 Debug `437e65b5fbb20b40eb8d27e18a7f85f80551b916c8132d7455c2301bf840d83b`, Release `789a84ded6272179e341fd0860f1e215be28d6e5bc71a92a12fbf9e96925d45f`. Export de référence intact : Kit `8bf362e972a3a3a48e76cbc83799a289c353732e`. La [qualification de liaison](../toolchain/test-entropy-consumers.py) remplace uniquement kit-core.o dans la commande Clang/LLD réelle, vérifie les inventaires des fournisseurs, la fermeture Python et la sélection des archives ; aucune installation ni exécution cible. Le cœur change : une égalité nominale des symboles ne suffit pas pour autoriser une transition additive du SDK. CPython initialise notamment son état aléatoire avec GRND_NONBLOCK ; la validation réelle du démarrage et le plan de transition restent ouverts dans [#884](https://github.com/Nabouna32/PS4-Kit/issues/884). [Procédure console](a-tester.md#-entropie-système-884).

## ⏱️ Conversion rapide de l’horloge monotone · #651

Le runtime conserve son chemin `CLOCK_MONOTONIC` ancré sur l'horloge réelle du noyau et converti par TSC en point fixe 32.32. La référence doit être complète (fréquence, secondes/nanosecondes valides et conversion représentable). Avant chaque calcul, un compteur antérieur à l'ancre ou une addition non représentable entraîne un appel à la **vraie horloge noyau** ; pas de valeur mise en cache fictive ni date immense due à un sous-dépassement. Un pointeur nul est également adressé au fournisseur réel. Les autres horloges restent inchangées. Sans verrou global dans le chemin chaud : compteur diagnostique atomique relâché uniquement lorsqu'option active (lecture externe atomique recommandée via l’en-tête `ps4_kit.h`). Ce correctif ne démontre ni une synchronisation TSC intercœur ni la monotonie après suspension ; pas de résultat ni de fréquence matérielle inventés.

🟢 [Calcul borné](../toolchain/test-clock-fast.cpp) et [extraction du vrai wrapper](../toolchain/test-clock-wrapper.py) testés ASan/UBSan : ancre/frequence invalides, TSC en recul, débordement, normal, arguments nuls et échec noyau conservé ; sept scénarios wrapper, quatre threads et 4000 lectures diagnostiques exactes. L’ancien wrapper échoue au cas de recul (n'appelle pas le noyau). Unités `ps4_runtime.cpp` C++20 Orbis Debug/Release compilées sur SDK 1813019 et LLVM 23.1.8 ; 17 symboles `__wrap_*` inchangés. Aucun nouvel export ni observation console. La future qualification du runtime devra distinguer cette protection de mesure de toute performance ou synchronisation réelle.

## 🧪 Opérations mémoire SIMD du runtime (#645)

Les cinq fonctions SSE2 existantes `memcpy`, `memmove`, `memset`, `memcmp`, `bcmp` restent le même fournisseur générique pour les applications et Mesa. `memmove` traite taille zéro et adresses identiques avant calcul, compare les adresses entières sur l’ABI x86-64, et ne compare plus des pointeurs d’objets distincts (opération non définie en C). Les boucles bornent leur index par soustraction ; aucun chargement hors de la plage requise. Pas de modification de l’ABI ni de remplacement du chemin SIMD par une copie lente.

[Contrôle hôte](../toolchain/test-string-simd.c) : 37 tailles × 256 couples d'alignements, tous les chevauchements de 0 à 257 octets et décalage −32 à +32, 128 positions de premier octet divergent, deux allocations distinctes et pages de garde (tailles jusqu'à 257 et page entière), comparaison à la libc. Les cinq symboles sont renommés uniquement sur hôte pour ne pas interposer les fonctions des sanitizers. ASan/UBSan à O0 avec `pointer-compare` (ancien code échoue avec `invalid-pointer-pair`, nouveau passe), puis à O2 sans `pointer-compare` (LLVM peut réécrire une comparaison entière valide en comparaison de pointeurs LLVM instrumentée). O2 conserve ASan/UBSan et les pages gardées. Les tests sont intégrés à `ps4-kit check`.

Objets cible LLVM 23.1.8 Debug 11 224 et Release 3 152 octets, cinq symboles publics exacts et seule référence externe au mode runtime correspondant. Aucun export actif ni consommateur relinké ; qualifier avec la prochaine construction du runtime. Aucun gain de performance mesuré ni essai matériel revendiqué.

## 🔁 Promotion vers le SDK unique

### ⚙️ Synchroniser l'export standard

Sur un poste avec les entrées de construction déjà préparées, utiliser une
seule commande depuis le checkout propre et synchronisé sur `main` :

```bash
./ps4-kit sync-sdk          # plan en lecture seule
./ps4-kit sync-sdk --apply  # export, vérification, check, promotion
```

Le plan ne lance aucun build. Si le SDK stable correspond déjà au commit
fusionné, la commande ne fait rien ; un candidat exact déjà construit est
réutilisé. Sinon, l'export utilise le runtime, Mesa, les archives et les outils
locaux existants (voir `--help` pour les chemins).

Le LLVM du verrou est recherché lors du premier export ou contrôle : priorité à ~/dev/toolchains/llvm-VERSION/bin, sinon au PATH existant avec les compilateurs C et C++ de version exacte. Le PATH du shell appelant reste intact ; un plan ou un SDK déjà à jour ne requiert pas LLVM.

Aucun téléchargement
d'archive ni build de Kodi ou VLC n'est déclenché. Une entrée locale absente
ou incompatible reste une erreur explicite de préparation. L'ancien SDK
reste intact jusqu'au succès du contrôle et de l'échange atomique sous le
garde partagé. Le rollback précédent n'est jamais écrasé par automatisme :
sa retraite intervient après contrôle des consommateurs et des références. Si les deux exportations attestées sont strictement identiques sauf kit_commit, le plan distingue ROLLBACK_IDENTICAL. Après contrôle des références externes, sync-sdk --apply --retire-identical sauvegarde les manifestes légers, revérifie les deux inventaires, puis retire uniquement ce rollback identique sous la garde commune. Un export dont un fichier ou un contrat change reste protégé. À la fin de la promotion réussie, l’identité de l’ancien stable est connue ; la commande le conserve par renommage atomique sans remplacement sous ps4-kit-rollback-COMMIT-MANIFESTE (préfixes de 12 caractères). Le candidat est alors libre pour la prochaine fusion. Sans --retire-identical, même le précédent identique est archivé plutôt que supprimé. Un candidat orphelin préexistant ou une collision d’archive demeure explicitement protégé : aucun déplacement supposé. Pour un retour arrière volontaire, réintroduire l’archive vérifiée au chemin candidat libre avant la procédure de rollback. Aucune recompilation d’application n’est déclenchée.
Pour un PC de développement, `./ps4-kit sync-sdk --follow-main --apply`
vérifie la tête GitHub et la CI de main, actualise seulement un checkout propre
par fast-forward et délègue à la même synchronisation. Une modification
touchant les droits, le chargement, l'initialisation ou le mécanisme de
synchronisation n'est pas activée par une tâche non supervisée.
Sans `--apply`, `--follow-main` est une lecture seule.

### 🚀 Mise à jour à la demande

La synchronisation standard est déclenchée uniquement lorsque nécessaire :

- **Compilation d'une application** : sa commande de build doit vérifier et actualiser l'export avant de configurer ou compiler. Cette intégration reste à réaliser côté consommateur ([Kodi #1199](https://github.com/Nabouna32/Kodi-PS4/issues/1199)).
- **Mise à jour manuelle** : le raccourci Bureau Windows « Mettre à jour PS4-Kit » appelle `./ps4-kit sync-sdk --follow-main --apply` dans le checkout WSL.
- Si l'export vérifié est déjà à jour, la synchronisation ne reconstruit rien. Une mise à jour réutilise les entrées identiques ; les erreurs réelles restent visibles.

Aucune tâche Windows périodique ni recompilation automatique des applications n'est requise. Aucun paquet ou déploiement n'est déclenché.

L'objectif est un seul export actif `~/dev/toolchains/ps4-kit`. Préparer
au plus un candidat temporaire voisin `ps4-kit-candidate` depuis Kit
`main` fusionné ; qualifier le contenu, ses fournisseurs et son ABI
avant d'enregistrer l'empreinte complète dans la preuve du lot.
Le [garde de volume](../scripts/disk-guard.md) doit être actif ; ne pas
promouvoir pendant un build consommateur non couvert.

Le [script de promotion](../scripts/promote-sdk.py) vérifie le checkout
Kit propre, le vrai SHA de main distante et les inventaires complets des
deux exports. Fournir les SHA-256 de manifestes déjà attestés, ou
`absent` uniquement pour un premier export réellement inexistant.

```bash
python3 -B scripts/promote-sdk.py --candidate-manifest "$CANDIDATE_SHA" --current-manifest "$ACTIVE_SHA"
# Après qualification et revue du plan :
python3 -B scripts/promote-sdk.py --candidate-manifest "$CANDIDATE_SHA" --current-manifest "$ACTIVE_SHA" --apply
```

Le plan ne modifie rien. L'application refait tous les contrôles sous
le verrou commun. Pour un remplacement, elle préserve les dates des fichiers
strictement identiques du candidat et date les fichiers nouveaux ou modifiés au
moment de la promotion, après vérification des empreintes, modes, inode et volume.
Aucun octet, manifeste ou fichier de l'ancien export ne change. Les liens
symboliques et les fichiers à plusieurs liens sont refusés ; une anomalie
empêche l'échange. Elle échange ensuite les deux répertoires par `renameat2` atomique
sur le même volume, sans copier ni supprimer de fichiers, puis contrôle
les identités. En l'absence de stable, elle renomme sans écrasement.
L'ancien export reste au chemin candidat pour le retour arrière, possible
avec `--rollback --apply` et les deux empreintes inversées (ancien commit
ancêtre de main). Le script ne prétend pas certifier lui-même les preuves
externes ou la compatibilité effective de Kodi : le statut est
`PROMOTED_NOT_CONSUMER_VALIDATED` jusqu'aux contrôles du consommateur.
Ne retirer l'ancien export qu'après adoption effective et qualification
de ses consommateurs. Une erreur de volume, de manifeste ou d'identité
interdit toute copie/repli silencieux.

Sur le poste de référence, la première promotion LLVM 23.1.8 provenait de
`d0dc74aec912b665e48d7f42728d1f94a653460d`, manifeste
`5126c8466e5e6f4a20872db1af9e19cb9936f6bbb6ee5bb2a1bb117de8c33884`
(2938 fichiers, 19 archives Mesa). L'export stable suivant était
`18130193b2b641c16a3c2c5dcf303baec36ae74d`, manifeste
`a4a758181037cbda4879d33ed1b176eed3801970b466e4ee7390fd145492e3ad`
(2940 fichiers, mêmes 19 archives Mesa, 2938 fichiers identiques).
L’export actif du 30/12 est 958be85a3bb4ed5f9d02812147498d32dcf5d28c,
manifeste 49c4d5aff90de86c7127df69f9db84df1fcc4e00b60e3cbfcb67a7c7ab8730ef
(2 945 fichiers, dont 2 927 identiques). [Kodi #985](https://github.com/Nabouna32/Kodi-PS4/pull/985)
a lié les quatre fournisseurs actualisés et six reconnus compatibles ;
les dates préservées de 1 497 artefacts du préfixe ont permis 15 actions Ninja
au lieu d’une reconstruction du moteur. Main requalifié et ancien export retiré.
La conservation des dates est désormais intégrée aux scripts de promotion :
21 tests hôte, dont ancien/nouveau, rollback, mutation et lien dur refusé.
Aucune nouvelle promotion réelle n'est effectuée par ce changement de script.
Le [lot réseau #611](https://github.com/Nabouna32/PS4-Kit/issues/611)
a qualifié le Kit et la liaison Debug de [Kodi #943](https://github.com/Nabouna32/Kodi-PS4/issues/943).
Aucun PKG ni nouveau test PS4 à ce stade. Le rollback reste protégé
jusqu'à intégration sur main et contrôle consommateur. Kodi [#912](https://github.com/Nabouna32/Kodi-PS4/pull/912)
a migré le verrou, et [#913](https://github.com/Nabouna32/Kodi-PS4/pull/913)
automatise la transition du préfixe et workspace après fusion consommateur.
La promotion LLVM 23 a été réalisée ; aucun autre export SDK actif
n'est nécessaire. Les preuves historiques ci-dessous ne sont pas
retaguées. Les fournisseurs autonomes suivent le
[contrat de promotion](fournisseurs.md#-préfixes-fournisseurs-actifs).
La rétention complète reste suivie dans #579 et Kodi #898.

## 🧩 Évolution additive et fournisseurs (#613)

L'identité de construction d'un fournisseur reste immuable. Les
configurations CMake de CrossGUID, LibRaw et CPython admettent le SDK
exact par défaut ; pour une évolution additive, le consommateur doit
fournir le SHA-256 du nouveau manifeste (`PS4_KIT_EXPECTED_MANIFEST_SHA256`)
et une preuve explicite (`PS4_KIT_ADDITIVE_PROOF`, chemin absolu,
et `PS4_KIT_ADDITIVE_PROOF_SHA256`). Le [vérificateur](../toolchain/verify-sdk-additive.py)
reconstitue le manifeste de construction octet par octet en ôtant
uniquement les en-têtes Kit ajoutés attestés et en rétablissant son commit.
Il contrôle aussi l'inventaire réel du SDK candidat. Aucune modification
d'un fichier existant, du runtime, de l'ABI ou des archives ne bénéficie
de ce raccourci. Les contrôles des profils, dépendances, zlib et licences
restent applicables. Une preuve absente ou divergente arrête CMake.
Qualification du 30 décembre : le [témoin des paquets](../toolchain/test-sdk-additive-packages.py)
a utilisé les archives anciennes exactes de CrossGUID, LibRaw et CPython,
sans les reconstruire ni modifier leurs manifestes. Le témoin temporaire
rejoue uniquement les nouveaux fichiers CMake et lie le consommateur au
SDK 1813019. Les six liaisons et conversions OELF Debug/Release passent ;
sans preuve, les six configurations refusent l'ancien paquet. Les
douze fixtures de refus/acceptation (dont six CMake) passent. Les
[preuves et empreintes exactes](https://github.com/Nabouna32/PS4-Kit/issues/613)
ne constituent pas une exécution PS4.
Pour produire une preuve de transition depuis deux exports existants :
```bash
./ps4-kit diff "$OLD_SDK" "$NEW_SDK" --additive-proof > proof.json
```
La commande vérifie les deux inventaires, refuse les racines redirigées
et ne produit la preuve que si le contrat précédent est reconstitué
octet pour octet. Elle ne modifie aucun export ni fournisseur et ne
déclenche aucune promotion. Une différence interdite produit une erreur,
pas une preuve. Les tests de non-régression couvrent les changements
de fichiers existants, les archives ajoutées et les inventaires altérés (#856).

Les fournisseurs actifs dont la qualification remonte à un manifeste
précédent utilisent maintenant le catalogue
[des ajouts attestés](../toolchain/sdk-provider-additions.json), commun
aux résolveurs et à `ps4-kit info`. Chaque règle conserve le commit et
SHA de référence, le nombre de fichiers inchangés et les empreintes des
seuls en-têtes ajoutés. Le SHA du candidat réel est calculé à la
consultation, puis la preuve est reconstruite et l'inventaire physique
contrôlé ; aucune archive ni identité de construction n'est réécrite.
Une transition non couverte, un fichier existant modifié, un ajout autre
qu'un en-tête autorisé ou une fermeture fournisseur différente sont
refusés. Le statut `additive` est distinct de `matches` et de
`differs` ; les paquets sans identité continuent à suivre leur contrat
de qualification spécifique.

Qualification #858 : export candidat réel 1a8bc6e
(`f45120d6299d221609f3d9943dba8240b1c00cd79695efea40595b64ab57014f`),
2 948 fichiers identiques au SDK 368109b, un seul ajout
`include/ps4-kit/audio_port.h`, 19 archives Mesa identiques. Avant le
correctif, 32 profils de fournisseurs refusaient le nouvel export ;
après admission, 36 profils de fermeture (18 familles) sont qualifiés
et les 85 inventaires actifs sont contrôlés, sans reconstruire de
bibliothèque. Les trois familles JSON-C, Libconfig et Libsamplerate
conservent leurs identités 34ef602, reconstituées par deux ajouts exacts
(pad_haptics et audio_port). Le SDK actif reste inchangé pendant la
qualification (#858). Les témoins natifs Debug/Release passent :
16 liaisons images/audio/polices par CMake et pkg-config (dont TIFF
riche), 54 liaisons C/C++/CMake des codecs, LZ4 et libffi appel-only,
6 LibArchive/LZ4 et 6 liaisons pkg-config des trois fournisseurs
historiques. Les résultats sont des ELF/OELF inspectés, pas des
exécutions matérielles. Les tests de non-régression des résolveurs et
de `info` passent ; preuve et manifestes de construction inchangés.

Le contrôle complet `./ps4-kit check` de l'export 8184cd2
(2702bdfeafe42cac41589ac80af4c3cab4a113d347ee36a808c6c5919c6eb796)
a exposé une copie incomplète du témoin Mouse dans le script de test
(l'en-tête privé phase_metrics.h manquait). Après correction, le contrôle
complet hôte et Orbis Debug/Release passe, avec le nouveau témoin
audio_port en C/C++ et les refus de mélange de profils. Aucun test PS4.

Pour préparer le catalogue de compatibilité lors du **prochain ajout**
sans recopier les règles historiques :
~~~bash
./ps4-kit diff "$OLD_SDK" "$NEW_SDK" --provider-additions   toolchain/sdk-provider-additions.json > /tmp/sdk-provider-additions.next.json
~~~
Chaque ancienne règle doit reconstituer le manifeste de son origine
depuis l'export actif réellement vérifié. La nouvelle règle directe et
les règles historiques composées sont ensuite vérifiées à partir du
candidat. Une origine ambiguë, une règle devenue inapplicable ou une
modification non additive font échouer la commande. L'ancien catalogue
reste intact ; relire et versionner la sortie séparée avant de promouvoir
le SDK. Ne pas rediriger la sortie vers le catalogue d'entrée.

Qualification #861 : tests de trois générations, rejets de règles
altérées, doublons, changement de contenu et commit réutilisé. Rejeu
en mémoire à partir de la vraie preuve 368109b → 7f80145 et de la
preuve historique 34ef602 → 368109b : le catalogue composé est
strictement identique aux deux règles actuellement consommées. Aucun
nouvel export réel ni changement de fournisseur.

Qualification #869 : le candidat d216f00 est une extension additive du SDK
7f80145 : 2 949 fichiers identiques, 19 archives Mesa inchangées, seul
`include/ps4-kit/mdns_transport.h` ajouté. Le générateur prolonge les
trois origines sans réétiqueter les archives. Le nouvel inventaire
`ps4-kit info --all-providers` vérifie 87 familles sans refus (contre 16
familles rejetées avant mise à jour du catalogue). Le contrôle complet
du candidat hôte et Orbis Debug/Release passe, dont le transport ponctuel.
Aucune Exécution PS4 ; l'intégration consommateur reste distincte.

Les recettes embarquent les deux fichiers de contrôle dans les futurs
paquets ; les paquets actifs déjà qualifiés conservent leurs propres
manifestes et ne sont pas reconstruits sans besoin.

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

Une révision de provenance dont le seul changement est `kit_commit`, avec un inventaire et toutes les autres métadonnées identiques, est également admissible : la preuve contient zéro ajout et reconstitue exactement le manifeste précédent. Aucun changement de fichier, d’ABI ou de runtime n’est couvert par cette extension ; les contrôles d’intégrité physique restent obligatoires.

- **Reliaisons acceptées** : les 17 groupes de la première suite et les 37 groupes historiques (LCMS2 commun) ont réellement passé leurs témoins canoniques sur c9cef58 ; les paquets conservent leurs identités d'origine. Le consommateur doit encore reconfigurer, recompiler et vérifier son produit complet sur le nouvel export.
- **Verrou SDK de test** : TIFF core/riche refuse le nouveau manifeste et n'a pas été relinké. Les anciens paquets CPython, libaom, WavPack, mpg123, SpeexDSP, libavif et le profil FFmpeg riche exigeaient également le manifeste 1bec123 dans leurs tests/identités. Xiph et libopusenc ont depuis été corrigés : contrat ABI réel, fermeture réellement utilisée et nouvelles liaisons attestées dans [intégration Xiph](integration.md#-audio-xiph-statique-hdr). Ils restent intacts et non requalifiés pour c9cef58 ; CPython dispose désormais d’un nouveau paquet distinct [qualifié par #552](fournisseurs.md#-chemins-pyconfig-explicites-552), sans promotion du runtime applicatif. Actualiser le contrat par un lot dédié, attestant explicitement la nouvelle combinaison ou reconstruisant un paquet distinct ; ne pas modifier les paquets ni contourner leur refus.
- **Origine SDK de construction** : ce verrou historique a été levé pour MariaDB (#953), libdeflate (#957), LERC (#958) et libvpx. Les nouvelles constructions vérifient l’export réel et attestent son identité dans les inventaires cibles. Les preuves H/D/R sont dans les fiches [fournisseurs](fournisseurs.md) et [codecs vidéo](video-codecs.md#-libvpx-statique-1170--vp8vp9). Les paquets existants compatibles restent réutilisables ; recompiler uniquement si les entrées pertinentes changent, lier à nouveau les consommateurs concernés. Aucune qualification PS4 déduite.
- Les restrictions #357 (FD Orbis) et [essais AVC](videodec2.md) restent indépendantes de cette preuve. Aucun SDK consommateur n'est promu par ce lot.

## 📚 Inventaire des en-têtes publics · #649

Le répertoire `runtime/ps4-kit` possède désormais un inventaire exhaustif dans `toolchain/export-sdk.py` : **25 en-têtes publics dans l’inventaire source**, dont la souris expérimentale et ses transitions génériques (#665) et le transport mDNS ponctuel candidat (#869), et `cpython-fd-policy.h` privé au fournisseur CPython (copié dans son propre préfixe et attesté par son manifeste). Tout nouveau fichier doit être classé explicitement ; fichier absent, non classé, lien ou collision en sortie bloque la copie. Le sample Mouse consomme `PS4Kit::Mouse` depuis le package CMake, sans dépendance au chemin source. La cible centralise les trois bibliothèques nécessaires au sample, et `libSceMouse.so` est contrôlé à l'export. Le candidat ne donne pas une preuve matérielle de la souris.

[Contrôle hôte](../toolchain/test-sdk-public-headers.py) : comparaison octet par octet des 20 en-têtes, cinq refus et métadonnées CMake. Liaison du sample via fixture de métadonnées/header et SDK réel 1813019 : Debug 792 360 et Release 763 288 octets, quatre imports Mouse et trois bibliothèques vérifiés. `test-app-modes.sh` ajoute ce consommateur aux futurs contrôles d'export. Aucun troisième SDK ni nouvel export actif créé.

## 📦 Interfaces OpenOrbis

L’export reprend les 422 bibliothèques de liaison de lib/*.so de l’archive OpenOrbis 0.5.4 verrouillée. Une collision avec une entrée du runtime exige des octets identiques. Chaque fichier est contrôlé par le manifeste. La présence d’une interface autorise la liaison, sans garantir les signatures, les droits ou la disponibilité sur console. Les archives statiques et objets de démarrage relèvent du runtime LLVM verrouillé et de contrôles distincts.

[Compiler une application](profil-llvm22.md) · [Préparer Mesa](mesa-offscreen.md) · [VideoOut](mesa-native.md)

## 🔤 Limites du type wchar_t Orbis

L'ABI du Kit conserve `-fshort-wchar` (16 bits non signé). Les deux en-têtes OpenOrbis 0.5.4 verrouillés `stdint.h` et `wchar.h` sont adaptés dans les copies publiques `include/` et `libc-overlay/`, selon les limites du compilateur : WCHAR_MAX=65535 et WCHAR_MIN=0. L'ancien SDK 5b55519 annonçait 4294967295. `wint_t`, WINT_MAX et WEOF restent distincts et inchangés. Aucun changement de type, d'archive ni de recette du runtime qualifié.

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

Le [verrou du runtime](../toolchain/orbis-runtime.lock) identifie les archives LLVM verrouillées
et OpenOrbis 0.5.4. Utiliser des chemins absolus et des sorties neuves.
Le kit conserve les licences des composants tiers.

```bash
./ps4-kit prepare --llvm-archive "$LLVM" --openorbis-archive "$OPENORBIS" --output "$RUNTIME"
./ps4-kit build-runtime "$RUNTIME"
./ps4-kit inputs --openorbis-archive "$OPENORBIS" --output "$C_INPUTS"
```

La commande `build-runtime` choisit le contrat de métadonnées des fichiers
d’Orbis pour le LLVM verrouillé, sans option graphique. Réutiliser un runtime déjà
compatible pour les itérations. Si le dossier provient d’une ancienne
disposition, préparer un nouveau chemin ; ne pas mélanger ses archives.

## 🔄 Migrer une application

PS4 Kit conserve un seul contrat de compilation. LLVM 23.1.8 utilise un `wchar_t` de 16 bits. Le champ `st_size` de `struct stat` commence à l’octet 72. [A05](https://github.com/Nabouna32/PS4-Kit/issues/168) a confirmé la taille d’un fichier par `stat`, `fstat` et la position de fin sur PS4.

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

L’export du Kit contient les [en-têtes NV12](nv12.md) pour mesurer et
copier des plans déjà accessibles au CPU. Ils ne nécessitent aucune API
graphique supplémentaire et ne chargent aucun décodeur.

## Compiler avec Autoconf

L’export du Kit fournit `ps4-kit-cc` et `ps4-kit-c++` pour les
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

Depuis #209, la recette ajoute les inclusions standard manquantes de Net, Http, Ssl, Keyboard, CommonDialog, ImeDialog et MsgDialog dans le seul export. Le [registre OpenOrbis 0.5.4](../toolchain/orbis-includes.json) fixe les empreintes des fichiers avant adaptation. Une différence arrête la construction. Les déclarations restent originales sauf corrections ABI documentées et contrôlées. Un ancien export doit être reconstruit.

### 📚 Inclusions NP et RTC autonomes (#1017)

L’audit de l’export 09c0e14 a constaté l’échec de NpCommon, NpManager et NpTrophy lorsque les en-têtes sont inclus seuls. Le [registre de préfixes](../toolchain/orbis-includes.json) ajoute uniquement stddef.h à NpCommon, stddef.h/stdint.h/stdbool.h aux types NP et stdint.h plus la garde #pragma once au type RTC hérité (qui ne la possédait pas). NpManager et NpTrophy bénéficient de la dépendance corrigée ; leurs octets ne changent pas. Les trois sources sont identiques à l’archive OpenOrbis 0.5.4 verrouillée. Les déclarations, dispositions de structures et imports restent inchangés : aucune nouvelle ABI, aucun accès NP ni appel réseau.

Le [témoin](../toolchain/test-orbis-np-rtc-headers.py) contrôle la transformation et les six refus (source modifiée ou double préfixe), l’identité des préfixes précédents et la couverture. Exécuté avec --sdk sur 09c0e14 : les 30 inclusions originales d’en-têtes individuels échouent comme attendu (types standard manquants) ; après transformation, 42 compilations C/C++ (hôte, Orbis Debug, Release) réussissent : chaque en-tête inclus deux fois et les deux ordres combinés, sans aucun lien ni exécution. Le test a également réussi sur l’export actif 12e6fbc après fusion #1018 : manifeste 1488b25d7c1962d2073124fc37b93701b9ac20f789ca92662d3f51c7d84581c9, trois en-têtes seuls rafraîchis et 2 953 fichiers conservés. Aucune qualification matérielle ni nouvelle fonction revendiquée.

### 🔤 Alias C de l’en-tête Mono historique (#1019)

OpenOrbis 0.5.4 fournit un en-tête libmonovm.h dont les structures sont déclarées sous leurs balises C++ implicites, mais les mêmes noms ne sont pas définis en C. La [transformation](../toolchain/orbis-mono-header.py) insère dans la garde existante 32 typedef C des balises déjà présentes, sous #ifndef __cplusplus. Elle vérifie la source originale SHA-256 52cf03c05796ef55319209222da1bc27ae8629a9c7966b03e73191d22ba8f203 (archive locale exacte) et le résultat bda0977d1ad45953d5291f1583dee973b3d09e73befd7f692bf5818c361aca05. Retirer le bloc rétablit exactement les octets d'origine. Aucun membre, type de champ, prototype ni import ajouté ou modifié.

Le [témoin](../toolchain/test-orbis-mono-header.py) reproduit l’échec du C original, vérifie les 32 équivalences alias/balise, la sortie préprocesseur C++ inchangée et les tailles/alignements des 14 structures complètes plus 12 décalages de membres non bitfields. Sur SDK 12e6fbc, neuf objets sans lien (original C++, candidat C++ et C, hôte/Orbis Debug/Release) exposent les mêmes 320 octets de constantes, SHA-256 5a4c275b0a73e2058c416ab03938a73af00110a309b42e2946c3b53725ea4de4 dans les trois modes. Le résultat a aussi été reproduit sur l’export actif e5ea1bc (manifeste 54703f5b95560e8fe5f29c085d565243ba065563d05fca9aa1131a57d399bac6), avec un seul en-tête rafraîchi. Ce contrôle concerne exclusivement l'en-tête fourni : il ne qualifie aucun runtime Mono, aucune fonction ou ABI réelle de la console, ni un accès à des services.

### 📚 Dépendances d'inclusion restantes (#1032)

L'audit récursif Orbis sur l'export 7cd20b4 (manifeste e3a1b9304b93e40834ddfa355c61e7775d67e50f6576d3e1184bf51e7c9d21eb) a testé 189 en-têtes inclus deux fois : 174 réussites C17 et 176 C++20 en Debug. Neuf sources originales sont identiques octet pour octet à l'archive OpenOrbis 0.5.4 SHA-256 3c7cd5bb593ca74fa1c13fd59f3938dc0fc07985167f7275063019e63abe4526. Le [registre de préfixes](../toolchain/orbis-includes.json) fournit uniquement les dépendances suivantes ; aucun prototype ou type n'est inventé :

| En-tête | Inclusions nécessaires |
|---|---|
| AppInstUtil | stdbool.h |
| _types/bgft | stddef.h, stdint.h |
| Pigletv2VSH | stdint.h, stdbool.h |
| RegMgr | stddef.h |
| _types/common_dialog | stddef.h |
| _types/http | stdint.h |
| _types/ime_dialog | stddef.h |
| _types/net | stdint.h, stddef.h |
| SysCore | orbis/_types/kernel.h (type OrbisAppInfo existant) |

Les dépendants Bgft et _types/msg_dialog sont corrigés transitivement, sans modification de leurs octets. [Témoin](../toolchain/test-orbis-includes.py) : 9 préfixes exacts, 18 refus d'entrées modifiées/déjà préfixées, 20 échecs originaux reproduits et 22 inclusions doubles réussies dans chacun des modes Debug/Release, soit 44 contrôles du candidat sur SDK 7cd20b4 sans lien ni appel. Les en-têtes Font/FontFt (dépendance absente et ABI non étayée, #974) restent distincts.

### 🧪 Déclarations builtin LLVM (#1034)

Les deux en-têtes historiques libc.h/LibcInternal.h déclarent six fonctions atomiques __sync_*_16 avec des prototypes void incompatibles avec les builtin Clang. Les octets sources sont vérifiés dans la même archive OpenOrbis ; le registre retire uniquement ces six lignes exactes dans chaque copie exportée. Tous les autres octets restent inchangés ; aucun prototype inventé. La bibliothèque d'import libSceLibcInternal.so reste identique à l'archive (SHA-256 bb320b5b16601bd3a9a4a7ed7f4a2e68bd0138373838264909f349aedb3558a3) avec les six symboles présents. [Témoin](../toolchain/test-orbis-includes.py) sur 5c9e447 : huit refus d'entrées modifiées/manquantes/dupliquées, 24 échecs originaux reproduits et 26 inclusions doubles réussies dans chacun des modes Debug/Release, soit 52 contrôles syntaxiques. Les autres prototypes historiques restent non typés et produisent des avertissements de Clang : une inclusion réussie ne valide pas leur ABI ni leur coexistence avec tous les en-têtes standard. Aucune exécution PS4, modification de droits ou de runtime.

### 🧠 Capacité mémoire libkernel

Le lot [#632](https://github.com/Nabouna32/PS4-Kit/issues/632) corrige les pointeurs de sortie des deux relevés de capacité directe et flexible dans la copie exportée de `orbis/libkernel.h`, sans changer les stubs ni les APIs de droits. Il ajoute également l’inclusion standard `sched.h` nécessaire à l’autonomie de l’en-tête en C. Le [contrat de transformation](../toolchain/orbis-memory-abi.py) verrouille l’entrée OpenOrbis exacte et la sortie ; le runtime utilisait déjà ce contrat de pointeurs. Voir [OpenOrbis 0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/v0.5.4/include/orbis/libkernel.h) et la [preuve indépendante de l’API de sortie](https://git.tankantswebhosting.com/Seth/OrbisDesk/src/commit/f9d3bae2e793a7dfeafc9d50653b6127ced4eb64/native/hw_overlay.c). Aucun code tiers repris.

✅ Tests hôtes de transformation et refus (3 cas), échec de compilation attendu de l’ancien en-tête, quatre liaisons C/C++ Debug/Release avec le nouvel en-tête et LLVM 23.1.8, imports exacts. ⚪ Nouveau SDK non exporté : le SDK actif 1813019 contient encore l’en-tête original. Aucun résultat de mémoire réelle revendiqué ; aucune allocation ni mesure de la console par ce témoin. Kodi pourra supprimer ses déclarations locales à l’adoption de l’export.

La compilation isolée ne démontre ni présence de bibliothèque ni droit d’accès. Le cas Usbd est traité au niveau de l’en-tête ci-dessous ; Font/FontFt et les interfaces matérielles restent suivis dans #225 et #216. Les autres en-têtes hérités hors sélection gardent les limites de [l’inventaire historique](capacites-orbis.md).

### 🔌 En-tête Usbd autonome (#874)

La copie OpenOrbis 0.5.4 inclut un `libusb.h` absent. La recette
[de correction](../toolchain/orbis-usbd-header.py) vérifie les empreintes des
deux en-têtes originaux, remplace uniquement l'inclusion par
`orbis/_types/libusb.h` déjà fourni et déclare `libusb_control_setup` comme
type opaque. Toutes les signatures natives sont conservées.

Le [témoin](../toolchain/test-orbis-usbd-header.py) vérifie l'échec de
l'inclusion historique, puis C/C++ hôte, Debug et Release avec les en-têtes
SDK exacts et sans lien ni appel de périphérique. Les quatre refus de
transformation et le refus de types divergents sont également testés.
Aucune nouvelle bibliothèque libusb, aucun backend USB, aucune preuve d'ABI
matérielle ou d'autorisation d'accès. Ne pas mélanger ces types natifs
avec un en-tête libusb portable. L'accès aux volumes montés et les transferts
USB applicatifs sont deux sujets distincts (#216).
La correction est dans la recette et non dans le SDK actif tant que la
transition d'un en-tête existant n'est pas qualifiée avec ses consommateurs.
Le contrat d'export additif ne doit pas être contourné pour ce changement.

## 🎨 Compléments OpenOrbis 0.5.4

L’export local inclut les en-têtes SDL2 2.0.9, SDL2_image, FreeType 2.5.1 et stb, ainsi que les trois archives SDL. Les déclarations FreeType de cette distribution passent par `proto-include.h` et la liaison par `-lSceFreeType`. Voir le [test C et C++](../toolchain/test-openorbis-media.c) et les options de [liaison](../toolchain/check-runtime.sh). La compilation ne qualifie ni l’affichage ni les décodeurs sur console. Vérifier les licences et la sécurité des versions avant toute redistribution.

Les archives crypt, resolv, rt, util et xnet sont vides en amont. Elles permettent les options de liaison historiques sans fournir de nouveau symbole. Conserver le démarrage, libc++ et les objets du runtime LLVM du Kit. Ne pas injecter les anciens en-têtes C++ et libc++experimental dans ce runtime. Les exécutables hôtes, modèles et données de tests amont restent dans l’archive source.

### 🔍 Inventaire de la distribution

Le [tableau attendu pour le prochain export des 2 595 fichiers](evidence/openorbis-0.5.4.tsv) distingue les fichiers identiques, les chemins dont le contenu diffère et les composants hors export. Le tableau couvre le sens OpenOrbis vers PS4 Kit. Une différence de contenu ne prouve ni équivalence ni perte de fonction. Le Kit adapte notamment les interfaces réseau, vidéo et graphiques. Les 53 anciens fichiers C++, six objets de démarrage et libc++experimental restent exclus. Les 379 annexes stb comprennent les tests, données et documents amont.

Les exclusions sont qualifiées par famille : samples/ contient les exemples, src/ les sources et modèles amont, bin/ les outils hôtes, extra/ les installateurs et modèles de projets, docs/ la documentation amont, scripts/ les outils de construction, tests/ les tests et build/ les recettes de distribution. Ils ne sont pas des interfaces de liaison à copier dans le SDK. Les fichiers racine de documentation et de distribution restent dans l’archive. Les annexes stb et les anciens éléments du runtime C++ sont classés séparément. Une nouvelle famille absente du manifeste et non qualifiée provoque une erreur, notamment une bibliothèque manquante sous lib/ ; elle doit être examinée avant modification de l’inventaire.

Chaque export compare les chemins et les états à ce tableau avant de produire le manifeste. Une suppression, un ajout amont ou un changement de catégorie interrompt la production. Une évolution volontaire exige une revue du tableau dans la même PR. Le contrôle ne mesure pas les fonctions disponibles sur console et ne détecte pas à lui seul un changement entre deux adaptations déjà classées différentes.

Après vérification d’un export produit par la recette actuelle, reproduire le tableau et vérifier les écarts avec les commandes suivantes. Le SDK actif 1813019 précède #632 : son `libkernel.h` est encore identique à l’amont, différence attendue par rapport au nouveau tableau.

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

Avec le LLVM verrouillé, GNU readelf et create-fself (révision f2da6229684ce320f673c06fceac9c218f621788) dans le PATH, lancer depuis la racine du dépôt les commandes suivantes.

```bash
./ps4-kit check-interfaces "$SDK" --jobs 4 > interfaces.tsv
diff -u docs/evidence/llvm22-interface-links.tsv interfaces.tsv
```

Le [relevé par bibliothèque](evidence/llvm22-interface-links.tsv) couvre l’export 9bb7939. Pour chaque bibliothèque, un symbole témoin est référencé sans appel en Debug et Release. Le contrôle vérifie la provenance dans la trace du lieur, la dépendance ELF, le symbole importé, la création de l’eboot et le nom de bibliothèque après conversion. Seul l’export fournit les bibliothèques au pilote et au convertisseur. Les outils hôtes et les ressources de création du PKG restent séparés.

Ces 844 contrôles ne valident ni chaque fonction, ni les permissions ou modules disponibles au lancement sur PS4. Certaines interfaces correspondent à des métadonnées. Le test multimédia couvre séparément les archives SDL et les en-têtes stb. La sonde USB et la sonde vidéo utilisent aussi l’export pour la résolution des bibliothèques par create-fself.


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

## 📚 Renvois historiques vers les fournisseurs

Le [catalogue](fournisseurs.md) porte désormais les fiches et procédures détaillées. Les titres ci-dessous préservent les anciennes ancres (y compris les sous-sections de qualification) sans recopier leurs preuves. [Version historique intégrale](https://github.com/Nabouna32/PS4-Kit/blob/8d031753fd673315075b699576d7f06b55221df5/docs/sdk-llvm22.md).

## 🖼️ SDL2_image facultatif

[Fiche et preuves dans le catalogue](fournisseurs.md#-sdl2_image-facultatif).

## 🔤 FreeType 2.15.0 facultatif

[Fiche et preuves dans le catalogue](fournisseurs.md#-freetype-2150-facultatif).

### 📦 Fournisseur précompilé relocalisable

[Fiche et preuves dans le catalogue](fournisseurs.md#-fournisseur-précompilé-relocalisable).

### 🧩 Paire finale riche FreeType 2.15.0 / HarfBuzz 15.2.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-paire-finale-riche-freetype-2150--harfbuzz-1520).

### 🔤 HarfBuzz 15.2.0 : étape intermédiaire du profil typographique riche

[Fiche et preuves dans le catalogue](fournisseurs.md#-harfbuzz-1520--étape-intermédiaire-du-profil-typographique-riche).

### 🔁 Profil riche intermédiaire : bootstrap sans HarfBuzz

[Fiche et preuves dans le catalogue](fournisseurs.md#-profil-riche-intermédiaire--bootstrap-sans-harfbuzz).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification).

### 📜 Notices

[Fiche et preuves dans le catalogue](fournisseurs.md#-notices).

## 🌐 WebP 1.6.0 facultatif

[Fiche et preuves dans le catalogue](fournisseurs.md#-webp-160-facultatif).

## 🗜️ liblzma statique (XZ Utils 5.8.5)

[Fiche et preuves dans le catalogue](fournisseurs.md#-liblzma-statique-xz-utils-585).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-1).

## 🗜️ Zstandard statique 1.6.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-zstandard-statique-160).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation-1).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-2).

## 🗄️ SQLite statique 3.55.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-sqlite-statique-3550).

### 📁 Contrat VFS Orbis (#354)

[Fiche et preuves dans le catalogue](fournisseurs.md#-contrat-vfs-orbis-354).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation-2).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-3).

## 📄 Expat statique 2.11.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-expat-statique-2110).

### 🔒 Entropie et ressources

[Fiche et preuves dans le catalogue](fournisseurs.md#-entropie-et-ressources).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation-3).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-4).

## 🗜️ bzip2 statique 1.0.8

[Fiche et preuves dans le catalogue](fournisseurs.md#-bzip2-statique-108).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation-4).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-5).

## 🐍 CPython statique 3.14.11 (#338)

[Fiche et preuves dans le catalogue](fournisseurs.md#-cpython-statique-31411-338).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation-5).

### 🔧 Chemins PyConfig explicites (#552)

[Fiche et preuves dans le catalogue](fournisseurs.md#-chemins-pyconfig-explicites-552).

### 🔧 Disponibilité de uname sur Orbis (#554)

[Fiche et preuves dans le catalogue](fournisseurs.md#-disponibilité-de-uname-sur-orbis-554).

### 🧪 Qualification et capacités

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-et-capacités).

## 🗜️ Brotli statique 1.2.1 (#362)

[Fiche et preuves dans le catalogue](fournisseurs.md#-brotli-statique-121-362).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation-6).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-6).

## 📷 Exiv2 statique 0.28.9

[Fiche et preuves dans le catalogue](fournisseurs.md#-exiv2-statique-0289).

### 📹 Profil riche XMP et métadonnées vidéo

[Fiche et preuves dans le catalogue](fournisseurs.md#-profil-riche-xmp-et-métadonnées-vidéo).

### 📹 Extension ASF qualifiée

[Fiche et preuves dans le catalogue](fournisseurs.md#-extension-asf-qualifiée).

## 🧱 fmt statique 12.2.1

[Fiche et preuves dans le catalogue](fournisseurs.md#-fmt-statique-1221).

## 🧱 spdlog statique 1.17.0 — fermeture fmt compilée

[Fiche et preuves dans le catalogue](fournisseurs.md#-spdlog-statique-1170--fermeture-fmt-compilée).

## 📄 TinyXML2 statique 11.0.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-tinyxml2-statique-1100).

## 📄 TinyXML legacy statique 2.6.2

[Fiche et preuves dans le catalogue](fournisseurs.md#-tinyxml-legacy-statique-262).

## 🔎 PCRE2 statique 10.50 — Unicode sans JIT

[Fiche et preuves dans le catalogue](fournisseurs.md#-pcre2-statique-1050--unicode-sans-jit).

## 📦 LZO statique 2.10

[Fiche et preuves dans le catalogue](fournisseurs.md#-lzo-statique-210).

## 🔤 fstrcmp statique 0.7.D001

[Fiche et preuves dans le catalogue](fournisseurs.md#-fstrcmp-statique-07d001).

## 🧱 FlatBuffers 26.12.11 — flatc hôte et runtime C++ assortis

[Fiche et preuves dans le catalogue](fournisseurs.md#-flatbuffers-261211--flatc-hôte-et-runtime-c-assortis).

## 🖼️ libjpeg-turbo statique 3.2.2 — JPEG et TurboJPEG SIMD

[Fiche et preuves dans le catalogue](fournisseurs.md#-libjpeg-turbo-statique-322--jpeg-et-turbojpeg-simd).

## 🖼️ WebP statique 1.6.0 — image, animation et SharpYUV

[Fiche et preuves dans le catalogue](fournisseurs.md#-webp-statique-160--image-animation-et-sharpyuv).

## 🖼️ LibTIFF statique 4.7.2 — C/C++, codecs et BigTIFF

[Fiche et preuves dans le catalogue](fournisseurs.md#-libtiff-statique-472--cc-codecs-et-bigtiff).

### 🗺️ Profil TIFF riche avec LERC et libdeflate

[Fiche et preuves dans le catalogue](fournisseurs.md#-profil-tiff-riche-avec-lerc-et-libdeflate).

## 🎧 TagLib statique 2.3.2

[Fiche et preuves dans le catalogue](fournisseurs.md#-taglib-statique-232).

## 🎨 Little CMS statique 2.20 (ICC)

[Fiche et preuves dans le catalogue](fournisseurs.md#-little-cms-statique-220-icc).

## 📦 libplist statique 2.9.1

[Fiche et preuves dans le catalogue](fournisseurs.md#-libplist-statique-291).

## 🖼️ libavif statique 1.4.2 — image AV1

[Fiche et preuves dans le catalogue](fournisseurs.md#-libavif-statique-142--image-av1).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-7).

## 📷 LibRaw statique 0.22.3 — photos RAW/DNG

[Fiche et preuves dans le catalogue](fournisseurs.md#-libraw-statique-0223--photos-rawdng).

## 🗺️ LERC statique 4.3.1 — compression raster numérique

[Fiche et preuves dans le catalogue](fournisseurs.md#-lerc-statique-431--compression-raster-numérique).

## 📦 Libdeflate statique 1.27

[Fiche et preuves dans le catalogue](fournisseurs.md#-libdeflate-statique-127).

## 📦 LZ4 statique 1.12.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-lz4-statique-1120).

## 📦 libarchive statique 3.8.12 (archives en lecture)

[Fiche et preuves dans le catalogue](fournisseurs.md#-libarchive-statique-3812-archives-en-lecture).

### 🔧 Profil libarchive avec LZ4 1.12.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-profil-libarchive-avec-lz4-1120).

## 📦 nlohmann/json 3.12.0 (en-têtes C++)

[Fiche et preuves dans le catalogue](fournisseurs.md#-nlohmannjson-3120-en-têtes-c).

## 📝 libass statique 0.17.5 / rendu ASS riche

[Fiche et preuves dans le catalogue](fournisseurs.md#-libass-statique-0175--rendu-ass-riche).

## 🔤 libunibreak statique 8.0.1 / Unicode 17.0.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-libunibreak-statique-801--unicode-1700).

## 🔤 FriBidi statique 1.0.18 / Unicode 18.0.0

[Fiche et preuves dans le catalogue](fournisseurs.md#-fribidi-statique-1018--unicode-1800).

## 🔑 CrossGUID statique 0.2.3 — UUID v4

[Fiche et preuves dans le catalogue](fournisseurs.md#-crossguid-statique-023--uuid-v4).

## 🔤 UtfCpp 4.2.1 header-only

[Fiche et preuves dans le catalogue](fournisseurs.md#-utfcpp-421-header-only).

## 📄 pugixml statique 1.16

[Fiche et preuves dans le catalogue](fournisseurs.md#-pugixml-statique-116).

## 📄 libxml2 statique 2.15.4

[Fiche et preuves dans le catalogue](fournisseurs.md#-libxml2-statique-2154).

### 🔒 Contrat entropy et ressources

[Fiche et preuves dans le catalogue](fournisseurs.md#-contrat-entropy-et-ressources).

### 📦 Préfixe et consommation

[Fiche et preuves dans le catalogue](fournisseurs.md#-préfixe-et-consommation-7).

### 🧪 Qualification

[Fiche et preuves dans le catalogue](fournisseurs.md#-qualification-8).

## 🔤 Fontconfig statique 2.18.2

[Fiche et preuves dans le catalogue](fournisseurs.md#-fontconfig-statique-2182).

## 📄 libxslt statique 1.1.45 / EXSLT 0.8.25

[Fiche et preuves dans le catalogue](fournisseurs.md#-libxslt-statique-1145--exslt-0825).

## 🔧 Sémaphores POSIX natifs (#968)

VLC 01.10 sur le SDK 0851c924 a reproduit une erreur EINVAL dans sem_post lors de l'ouverture du décodeur logiciel HEVC ; la pile symbolisée correspond à OpenVideoCodec → post_mt → vlc_sem_post. L'archive OpenOrbis appelle ksem_init avec l'adresse de l'identifiant mais passe ensuite cette adresse à ksem_post, alors que le [contrat FreeBSD](https://cgit.freebsd.org/src/tree/sys/kern/syscalls.master) attend l'identifiant par valeur.

L'export sélectionne les dix symboles POSIX sem_* de libkernel, déjà disponibles, en retirant seulement les neuf membres d'archive libc identifiés par empreinte et symboles. Aucun changement de déclaration C, du démarrage ou des droits. Le témoin POSIX utilise stockage pile/tas, attente bloquante et temporisée, signal inter-thread et cycle nommé hôte. Les objets des autres membres restent identiques.

🟢 Hôte : opérations, timeout, thread et sémaphore nommé. 🟢 Liens Debug/Release sur SDK 0851c924 avec archive isolée : dix imports sem_* et aucun ksem_* ; refus sans mutation d'un membre manquant. 🟢 VLC 01.11 (Kit c6a9bcc) : Benjamin confirme le 01/01 à 11:42 que le crash HEVC EINVAL 22 ne se produit plus. ⚪ Exécution du témoin POSIX complet et compatibilité conservée dans les autres cas à vérifier avec le [témoin](../toolchain/test-native-semaphore.c) et [protocole](a-tester.md#-sémaphores-posix-968). Le gel AVC reste distinct.

## ⏱️ Délais relatifs et absolus POSIX (#970)

VLC 01.11, Kit c6a9bcc : le décodeur AVC mettait au moins huit images en file, mais le rendu ne recevait qu'une image et l'audio continuait (1 449 blocs à 8 s). Rond bloquait dans input_Close après input_Stop. Le vout officiel attend la date de présentation avec mwait, sauf image forcée ; mwait utilise clock_nanosleep avec TIMER_ABSTIME. Le désassemblage du membre libc OpenOrbis clock_nanosleep.lo montre un appel à _nanosleep relatif sans conversion de la date, causant une attente de longueur incorrecte.

L'export remplace exclusivement ce membre, identifié par empreinte et symboles, par l'implémentation POSIX : différence entre date et horloge CLOCK_MONOTONIC/CLOCK_REALTIME ; échéance passée immédiate ; délai relatif préservé ; EINTR et rem conformes, horloges non supportées explicites. Le calcul CLOCK_REALTIME réévalue par tranches de 100 ms pour borner le retard en cas de réglage de l'horloge, faute de clock_nanosleep natif. Aucun changement de démarrage, d'en-tête ou de droits.

🟢 Tests hôte par horloge injectée : date future (200 ms, non des jours), passée, réveil précoce, saut realtime, interruption, délai relatif, erreurs et rem. 🟢 Liens D/R SDK c6a9bcc avec archive isolée SHA-256 5142e8e2ffa81e88d7b2dbc381d4eb4443151b7e4bf96ab1f3fc3002a5902206 ; alias interne et public, membres restants inchangés. ⚪ Essais matériels après correction ; [procédure](a-tester.md#-délais-posix-absolus-970).
