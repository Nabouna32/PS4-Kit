# 🛠️ Produire un export PS4 Kit

> Version : 1.3 | Dernière mise à jour : 2026-12-21 03:01 (Europe/Paris)

Construire le SDK dans un dossier isolé puis contrôler sa compatibilité avant de le fournir à une application.

[Compiler une application](profil-llvm22.md) · [Préparer Mesa](mesa-offscreen.md) · [VideoOut](mesa-native.md)

## 📡 Multicast IPv4

Les exports utilisent 12 et 13 pour `IP_ADD_MEMBERSHIP` et `IP_DROP_MEMBERSHIP` dans les deux chemins de recherche. La [sonde A03](https://github.com/Nabouna32/PS4-Kit/issues/161) a confirmé le retour local sur PS4. Les noms Linux `IP_RECVTTL` et `IP_RECVTOS` en conflit sont retirés. Les entrées verrouillées du runtime restent intactes. Régénérer le SDK et recompiler les consommateurs de ces macros. La découverte entre appareils reste à vérifier.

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

Le champ public `name` vaut `PS4 Kit`. Les identifiants techniques `profile=orbis-llvm22-native` et `stat_abi=orbis-stat72` préservent les contrats des consommateurs. Le premier désigne la cible graphique native. Le second est obligatoire même pour une application sans rendu. Les anciens exports sans ce contrat sont refusés. Les anciennes preuves restent consultables dans Git.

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

- Le contrat de `struct stat` provient du runtime/sysroot verrouillé, pas de Mesa ni d’une option d’application. Le manifeste garde l’empreinte de compatibilité. Le contrôle [C/C++](../toolchain/test-orbis-stat72.py) vérifie la taille, l’alignement et les champs publics du candidat Orbis ; il ne remplace pas un test sur console.
- Si l’arbre Mesa doit être reproduit dans un dossier de travail distinct, ajouter `--mesa-source "$MESA_SOURCE"` aux deux commandes. Sans cette option, utiliser un arbre Mesa déjà préparé et propre à la révision verrouillée. Ce choix ne modifie pas l’ABI du runtime.
- Pour remplacer la sonde EGL intégrée, passer `--probe /chemin/main.c` à `mesa`. La preuve enregistre l’empreinte du fichier.
- Pour reconstruire les objets du runtime séparément, utiliser `./ps4-kit runtime --sdk "$SDK" --output "$OUT"`. Lier ensuite `$OUT/lib/libps4kit-presenter.a` à la place de l’archive de l’export pour utiliser les modifications VideoOut. Une modification des wrappers exige un nouvel export complet.
- Le fichier `link.x` de l’export aligne le segment TLS sur 32 octets. Avec un runtime reconstruit séparément, utiliser `$OUT/link.x` avec les objets de ce même dossier.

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
les options `--expect-manifest-sha256`, `--expect-kit-commit` et
`--expect-stat-abi orbis-stat72`. Les valeurs attendues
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
