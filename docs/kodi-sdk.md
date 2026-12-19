# 🧰 Profil SDK Kodi LLVM 22

Version 1.8 · 2026-12-19 02:51 (Europe/Paris)

## 📌 Résumé

Exporter un préfixe local autonome depuis les entrées qualifiées : LLVM
22.1.2, ABI wchar_t 16 bits, OpenOrbis 0.5.4, Mesa 26.0.8 et VideoOut
natif. Le profil historique et le SDK de référence de Kodi restent
inchangés. Le candidat ne constitue ni une distribution SDK publique
ni une validation d'exécution sur PS4.

## 🧭 Contrat

- Le préfixe contient les headers C, libc++ 22 et Mesa ainsi que les
  overlays libc, les objets startup/runtime et les bibliothèques Orbis.
  Les anciens headers C++, SDL2, Freetype et stb d'OpenOrbis ne sont pas
  exportés ; les dépendances applicatives restent dans Kodi.
- Les 19 archives Mesa sont des archives ordinaires, avec identité et
  contenu des membres vérifiés (plus de dépendance aux fichiers objets
  du build Mesa). Le même zlib 1.3 cible est sélectionné par CMake et
  par le groupe de lien graphique. Aucun binaire de v1 n'est réutilisé.
- Les interfaces natives proviennent de l'archive OpenOrbis verrouillée.
  Les interfaces Net, NetCtl, AudioOut, Pad, UserService et Sysmodule
  sont disponibles pour les consommateurs suivants ; leur présence ne
  démontre pas leur comportement matériel.
- Le manifeste local enregistre l'identité des entrées, la version du
  kit, les empreintes des fichiers et leurs droits d'exécution. Il
  permet un contrôle d'intégrité, pas une signature ni un audit de
  redistribution exhaustif. Les notices fournies sont préservées.

## 🔧 Exporter

Préparer les entrées selon les [preuves de lien du runtime](../README.md)
et la [qualification Mesa native](kodi-mesa-native.md). `QUALIFIED`
désigne la sortie de qualification native contenant les trois objets
du presenter dont les empreintes sont enregistrées dans la preuve Mesa.
`SDK` doit être un répertoire neuf. Les sources du kit doivent être
commitées. Aucune archive de dépendance n'est téléchargée par l'export.

```bash
python3 -B toolchain/export-kodi-sdk.py export \
  --workspace "$WORK" --runtime "$RUNTIME" \
  --c-inputs "$C_INPUTS" --openorbis-archive "$OPENORBIS" \
  --kodi "$KODI" --qualified "$QUALIFIED" --output "$SDK"
python3 -B "$SDK/bin/verify-kodi-sdk.py"
```

Les deux arbres de headers runtime reconstruits indépendamment ont été
comparés et verrouillés dans
[le verrou headers](../toolchain/kodi-sdk-headers.lock.json).
Le manifeste de l'export est autonome et portable entre préfixes locaux ;
les compilateurs et outils LLVM 22.1.2 installés sur WSL restent des
prérequis. Conserver l'empreinte du manifeste dans le verrou du projet
consommateur, plutôt que d'accepter n'importe quel manifeste local.

## 🔗 Consommer avec CMake

```bash
cmake -G Ninja -S "$SOURCE" -B "$BUILD" \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" \
  -DPS4_KIT_EXPECTED_MANIFEST_SHA256="$SDK_MANIFEST_SHA256"
cmake --build "$BUILD"
```

Le toolchain fournit le triple Orbis, le sysroot, les paramètres ABI et
le lien du runtime. Il conserve les options de compilation explicitement
ajoutées par le consommateur. Les options incompatibles avec wchar_t 16
bits sont rejetées. Les programmes hôtes restent recherchés sur l'hôte ;
headers, bibliothèques et packages CMake sont recherchés côté cible.
Ne pas transmettre d'options supplémentaires qui injectent des chemins
hôtes dans les commandes de compilation. Pour chaque changement d'identité
du SDK, utiliser un nouveau build.

```cmake
find_package(PS4Kit CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE PS4Kit::Graphics)
```

L'interface graphique apporte l'ensemble ordonné des archives, dont
RADV intégralement retenue pour son enregistrement statique. Elle ne
duplique pas zlib. Le contrat de fenêtre EGL (token et taille) est
généré depuis le bridge dans `ps4-kit/kodi-window.h` ; les autres
headers du presenter sont internes.

Le wrapper `$SDK/bin/ps4-kit-pkg-config` fournit `egl`,
`glesv2`, `ps4kit-graphics` et `zlib`. Il ignore les chemins
pkg-config hérités de l'hôte. Pour un lien statique, préserver l'ordre
complet de `--static --libs`, notamment les groupes et whole-archive.
Préférer `PS4Kit::Graphics` dans CMake ; la qualification pkg-config
utilise la liste ordonnée des LDFLAGS, pas un import générique qui
réordonne les flags de lien. Le raccordement des recettes Autotools,
Meson et de leurs préfixes de dépendances reste à faire côté Kodi.

## 🧪 Qualification

```bash
python3 -B toolchain/test-kodi-sdk-path-boundary.py
python3 -B toolchain/test-kodi-sdk.py \
  --sdk "$SDK" --kodi "$KODI" --output "$OUTPUT"
```

La qualification déplace une copie du SDK dans un nouveau préfixe.
Sept consommateurs CMake compilent et lient les sources ABI C/C++,
destructeurs TLS, pbuffer, fenêtre EGL, lien par pkg-config, zlib et horloges.
Les imports sont attribués aux interfaces attendues. Les quatre refus
(wchar incompatible, mauvais SHA du manifeste, fichier modifié,
pkg-config hôte explicite) sont vérifiés ainsi que l'absence de fuite
d'un package hôte par l'environnement. Les flags C/C++ et de lien
explicitement définis par le consommateur sont exercés. Le contrôle de
relocalisation compare les composants de chemin complets : un préfixe
voisin comme `sdk-unwind24-test` n'est pas confondu avec `sdk-unwind24`.

Deux exports à partir des deux runtimes LLVM indépendants ont donné
des manifestes identiques (2 232 fichiers) ; les archives Mesa et
objets presenter sont les mêmes entrées qualifiées, pas un second
build à froid. Les 23 contrôles runtime, lien, TLS et sélection du
compilateur passent. Voir [preuves JSON](evidence/kodi-sdk-export.json).

## ⏱️ Correction du contrat temporel

La configuration LLVM précédente utilisait des essais de compilation
statiques pour détecter les bibliothèques. Le test de librt a donc
annoncé un succès sans réaliser de lien. Sur le profil Orbis, les
horloges sont fournies par le runtime et libkernel, pas par librt.

La recette LLVM fixe explicitement LIBCXX_HAS_RT_LIB=OFF. Le verrou
[du runtime corrigé](../toolchain/kodi-clock-runtime.lock.json) démontre
une reconstruction dont seuls deux objets diffèrent : chrono.cpp.o
et operations.cpp.o, strictement identiques après retrait de leur
section non chargée .deplibs contenant rt. Les headers, libc++abi,
libunwind et tous les autres objets restent identiques. Aucun
post-traitement des binaires livrés ni bibliothèque rt factice.

L'export exige maintenant ce runtime corrigé ; les entrées Mesa
qualifiées sont réutilisées sur cette preuve d'équivalence. Le test
SDK vérifie sept consommateurs, dont chrono et filesystem. Deux
exports identiques ; sur 2 232 fichiers, seul libc++.a diffère.
[Preuves de qualification](evidence/kodi-sdk-clock.json).
La migration du préfixe et de l'identité CMake consommateur relève
de Kodi. Ne pas modifier le manifeste d'un export historique.

## 🧵 Exceptions C++ des exécutables statiques

Le profil LLVM 22 active `LIBUNWIND_IS_BAREMETAL` pour libunwind uniquement.
Le script de liaison doit délimiter `.eh_frame` et `.eh_frame_hdr` et le lien
doit générer cet index avec `--eh-frame-hdr`. Le dérouleur lit ces tables
directement. La libc conserve son implémentation de `dl_iterate_phdr`.
Les exceptions traversant des modules dynamiques restent à qualifier.

Après compilation, exécuter `python3 -B toolchain/test-orbis-unwind.py chemin/libunwind.a`.
Ce test Linux x86-64 utilise GNU g++ et la véritable archive cible.
Il vérifie les symboles requis et le passage dans un destructeur avant
la capture de l'exception. Le contrôle comparatif du runtime vérifie
également que seul `libunwind.cpp.o` change dans cette archive.

La [qualification sur PS4](https://github.com/Nabouna32/ps4-kit/issues/24)
et la migration du SDK consommé par Kodi restent distinctes du test hôte.

## 🧵 Destructeurs TLS par thread

`__cxa_thread_atexit_impl` enregistre les destructeurs dans une pile propre
à chaque thread. Un destructeur qui crée un nouvel objet TLS doit faire
exécuter son nouveau destructeur avant les objets plus anciens encore en
attente ; le registre draine donc les réenregistrements immédiatement et ne
dépend pas de `PTHREAD_DESTRUCTOR_ITERATIONS`.

Après compilation, exécuter `python3 -B toolchain/test-thread-dtors.py`.
Les scénarios hôtes couvrent le retour normal, `pthread_exit`, l'ordre LIFO,
une chaîne réentrante supérieure à la limite pthread, l'échec du vidage de la
clé, l'isolation des threads et les échecs d'initialisation/allocation.
L'objet Orbis peut être compilé avec `--openorbis` et `--overlay`, mais n'est
pas exécuté par ce test. Le test de déroulement C++ s'exécute séparément avec
`python3 -B toolchain/test-orbis-unwind.py chemin/libunwind.a`.

Le runtime garde une durée de vie de code égale à celle du processus :
`dso_symbol` n'est pas utilisé et `dlclose` avec des destructeurs TLS pendants
n'est pas pris en charge. La sortie d'une application PS4 passe par
`ps4_kit_exit` : le shell ferme l'application puis `_exit` évite le teardown
CRT global qui avait provoqué des crashes GPU/VideoOut. Les destructeurs TLS
des threads qui se terminent pendant la vie de l'application restent exécutés ;
le teardown TLS du thread principal à la fermeture du processus n'est pas promis.

## 🚪 Sortie du processus et retour de main

Le CRT OpenOrbis appelle `__libc_start_main` depuis `crt1.o`. Son objet
`__libc_start_main.lo` appelle ensuite `exit` après le retour de `main`.
Le toolchain ajoute `--wrap=exit` uniquement aux exécutables applicatifs :
le linker redirige cette référence vers `__wrap_exit`, défini par le runtime.
Les sondes génériques du SDK ne reçoivent pas ce wrapper.

`ps4_kit_exit` vide les flux, demande au shell de fermer l'application,
puis utilise `_exit` si le shell ne termine pas le processus. Pour un
processus local lancé par l'application, `ps4_kit_set_exit_ends_process_only(1)`
choisit directement `_exit` afin de ne pas fermer l'application parente.
Aucun chemin ne lance le teardown global libc/C++ qui a provoqué les crashes
GPU/VideoOut historiques.

La qualification vérifie le manifeste SDK puis exécute :

```bash
python3 -B toolchain/qualify-kodi-runtime.py \
  --workspace "$WORKSPACE" --kodi "$KODI" --sdk "$SDK" \
  --output "$OUTPUT"
```

Elle vérifie l'objet CRT réel de `libc.a`, la transformation `exit` vers `__wrap_exit`,
la présence du wrapper dans le runtime compilé et sa portée limitée aux
applications. Ce contrôle est un lien relogeable, pas une exécution de
l'application ni une validation matérielle du shell Orbis.

### Diagnostic de taille des fichiers Orbis (#33)

Dans un sysroot LLVM 22 **vierge**, exporter `KODI_ORBIS_STAT72=1` avant la
préparation pour tester un champ `st_mode` de 16 bits. Les vérifications C et
C++ imposent 120 octets pour la structure et les offsets 72 et 80 pour la
taille et le nombre de blocs. Le type des arguments mode_t reste inchangé.
Le profil par défaut conserve son ABI. Reconstruire tous les consommateurs
avant qualification. Ne pas mélanger les deux dispositions dans un SDK.
La mesure matérielle de la taille seule ne qualifie pas les autres champs.

### 🧪 Qualification isolée de stat72

Le candidat GFX20 valide la lecture de taille dans Kodi. Pour étendre
cette ABI au runtime, préparer deux arbres LLVM 22 propres avec les
archives verrouillées et construire chacun avec
`KODI_ORBIS_STAT72=1 bash toolchain/build-kodi-runtime.sh "$RUNTIME"`.
Comparer les sysroots et le verrou `toolchain/kodi-stat72.lock.json`.
Seuls les objets libc++ directory_entry et operations changent dans
les trois archives du runtime par rapport à la référence unwind24.

Créer un espace graphique neuf avec les entrées hôtes qualifiées sous
`host-inputs`. Préparer zlib avec
`bash gpu/prepare-kodi-stat72.sh "$WORK" "$RUNTIME" "$ZLIB_ARCHIVE"`.
Ajouter `--mesa-source "$MESA_REFERENCE"` aux commandes de qualification
native et d’export. Le dépôt Mesa de référence fournit les objets Git.
Les patches sont rejoués dans un index privé et la copie générée est
vérifiée avant compilation. La preuve stat72 reste distincte de la
qualification graphique historique. Exécuter ensuite
`python3 -B toolchain/test-kodi-stat72.py "$SDK"` et les tests SDK.
Les deux chemins d’inclusion exposent la même déclaration de stat.
Le test C et C++ ne prouve pas les valeurs des champs sur console.

### Aléa Orbis pour le profil Kodi

Le cœur contient `ps4_random.c` pour que les consommateurs autonomes
résolvent `getrandom` avant la libc cible qui renvoie ENOSYS. Le symbole
faible de l'export laisse la priorité à la définition de Kodi dans
`OrbisRandom.cpp`. Le profil générique du kit reste inchangé.

Après la qualification habituelle, vérifier les deux résolutions avec
la source Piers préparée. Ce test effectue les deux liens et vérifie les
symboles des ELF sans les exécuter.

```bash
python3 -B toolchain/test-kodi-entropy.py --sdk "$SDK" \
  --provider "$KODI/build/piers-rc2/strict/xbmc/platform/orbis/OrbisRandom.cpp"
```

Qualification locale du code d'export `6f9eca1` avec le profil stat72.
Les sept consommateurs CMake et les quatre contrôles négatifs passent.
Le contrôle supplémentaire retrouve `W` pour le consommateur autonome et
`T` pour celui qui inclut la source Kodi. La sonde matérielle NABO00016
utilisait le cœur antérieur à la modification de liaison du symbole.

### Qualification complète du profil stat72

Sur un export stat72 neuf, utiliser un dossier de rapport inexistant et
le fournisseur Orbis de l’arbre Kodi préparé. Une commande couvre les
sept consommateurs habituels, les quatre rejets, les deux ordres des
en-têtes C et C++, le déroulement d’une exception sur hôte et les deux
liens de getrandom.

```bash
python3 -B toolchain/test-kodi-sdk.py --sdk "$SDK" --kodi "$KODI" \
  --output "$REPORT" \
  --stat72-provider "$KODI/build/piers-rc2/strict/xbmc/platform/orbis/OrbisRandom.cpp"
```

Le champ `stat72_checks` de `evidence.json` contient les résultats et
l’empreinte du fournisseur. Tous les contrôles complémentaires utilisent
le même SDK relocalisé. Aucun ELF cible n’est exécuté. Sans cette option,
la qualification historique reste disponible pour les autres profils.

### Développement du runtime

`python3 -B toolchain/export-kodi-sdk.py runtime --sdk "$SDK" --output "$OUT"`
compile le cœur, le registre des destructeurs, le tas, le réseau et les
fonctions de capacité disque à partir des sources locales. Le répertoire
de sortie doit être neuf et extérieur au SDK installé. Le compilateur
utilise les en-têtes de cet export vérifié. Un changement des symboles
à intercepter impose de régénérer le SDK et de reconfigurer le consommateur.

Les programmes qui possèdent leur propre gestion des chemins peuvent lier
`lib/ps4_statvfs.o` séparément avec les deux options de lien
`--wrap=statvfs` et `--wrap=fstatvfs`. Le profil CMake complet continue
de compiler les deux unités. Pour vérifier les cinq objets, exécuter
`python3 -B toolchain/test-local-runtime.py --sdk "$SDK"`.
