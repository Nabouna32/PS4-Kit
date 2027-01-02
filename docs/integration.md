# Intégrer PS4 Kit

> Version : 1.76 | Dernière mise à jour : 2027-01-02 01:39 (Europe/Paris)

[Accueil](../README.md) · [Guides](README.md)

## 🖥️ Prérequis

- **Hôte** : Linux ou WSL 2. Construire dans le système de fichiers Linux de WSL est nettement plus rapide que sur un lecteur Windows.
- **Outils de base** : Clang/LLD/outils LLVM 23.1.8 dans le `PATH` (suivre le verrou SDK), Python 3.11+, CMake 3.24+, Ninja et pkg-config.
- **Fabrication et packaging facultatifs** : définir OPENORBIS sur les ressources 0.5.4 et PKGTOOL sur la commande de packaging compatible. Ajouter create-fself au PATH. Pour toute application Kit destinée à un paquet, respecter le [contrat commun des modules runtime](app-runtime.md) et consulter [l’outillage hôte de packaging](packaging-host.md) : le packager générique refuse un stage ou un manifeste incomplet ; la compilation ne démontre pas la présence des modules runtime.
- **Graphisme/Mesa facultatifs** : glslangValidator ; Mesa requiert aussi Meson, Mako et PyYAML.
- **Console (uniquement pour les essais autorisés)** : PS4 compatible homebrew avec serveur FTP. Port par défaut : 2121 ; réglage par `PS4_FTP_PORT`.

## 🔎 Consulter le SDK installé

Sans compiler ni créer de cache, contrôler le SDK local et afficher ses véritables interfaces :

Sans chemin, `info` consulte `PS4_KIT_SDK` si défini, sinon le chemin stable `~/dev/toolchains/ps4-kit`. Un chemin explicite reste prioritaire. La racine sélectionnée est affichée dans le rapport lisible ; une racine absente, invalide ou redirigée est signalée sans repli vers une ancienne version. Les commandes JSON et les arguments générés conservent leur format.

```bash
./ps4-kit info
./ps4-kit info "$SDK" --json
./ps4-kit info "$SDK" --all-providers --json
./ps4-kit info "$SDK" --expect-kit-commit <commit-complet>
```

La commande vérifie l’intégralité de l’inventaire par le vérificateur du Kit, puis expose manifeste SHA-256, commit, en-têtes (publics et privés distingués dans le JSON), archives statiques, modules de liaison et cibles CMake **déclarées**. `--expect-manifest-sha256` permet d’imposer une empreinte connue. Une modification, un fichier imprévu ou un lien redirigé est refusé. Un inventaire cohérent ne constitue ni une signature de distribution ni une exécution réelle sur PS4. Le JSON versionné peut être consommé par un futur outil d’installation, en distinguant les identités portables (manifestes/profils) et les chemins locaux utiles au développeur. Pour les fournisseurs facultatifs, ajouter `--provider libconfig --provider json-c` (par exemple). La commande contrôle le préfixe `active` frère du SDK, l’ensemble des fichiers de chaque manifeste et les profils. Elle affiche la version et l’identité SDK si elles sont enregistrées, ou leur indisponibilité explicite ; elle ne choisit jamais un ancien paquet et ne parcourt pas les candidats. Un SDK identique ne démontre ni les API matérielles ni la compatibilité d’un autre consommateur. Pour découvrir toutes les familles actives en une seule commande, utiliser --all-providers au lieu de --provider. La paire FreeType/HarfBuzz vérifie aussi ses deux manifestes extérieurs et OpenSSL hôte vérifie son profil direct. Le JSON contient provider_errors ; les familles refusées restent visibles et la commande sort avec le code 1 si une seule est invalide, même si les autres sont valides. Aucun candidat ni préfixe versionné n’est parcouru. Sur le poste de référence (SDK 368109b), 31 familles, 66 paquets vérifiés, sans mutation ni compilation. Les versions proviennent du verrou JSON ou des champs Version littéraux des fichiers pkg-config attestés (version_source). Les modules sont exposés dans pkg_config_versions, sans interpréter de variables ni confondre une version pkg-config avec un tag de publication. Les valeurs différentes sont affichées séparément : LibXSLT 1.1.45 et LibEXSLT 0.8.25, sans version globale inventée. Relevé réel : 34 paquets par verrou, 29 par version pkg-config concordante et 3 profils LibXSLT à versions distinctes ; aucune erreur.

**Optimisation #876.** Une consultation multi-fournisseurs réutilise en
mémoire les preuves positives d'une même origine SDK durant cette seule
commande. Chaque manifeste de fournisseur est toujours contrôlé ; une
identité SDK ou un catalogue modifié est refusé, et l'inventaire physique
du SDK est revérifié avant la sortie si une preuve a été réutilisée.
Aucun cache disque, aucun résultat persistant et aucune relaxation des
contrats de compatibilité. Une ancienne règle additive n’est plus considérée applicable si le nombre de fichiers ou les octets du manifeste reconstruit divergent : l’inventaire indique alors un SDK différent et laisse la qualification réelle du fournisseur décider de sa réutilisation. Une preuve applicable reste vérifiée physiquement. Lors de la recherche d’un manifeste historique, la référence exacte est examinée en premier ; les règles additives manifestement non applicables sont écartées avant une preuve de transition. Seuls les refus de candidats pertinents sont journalisés, sans cache persistant ni confiance supplémentaire. Mesure 01/01/2027 05:22 (Paris), SDK a4b72e4, requête identique Theora/libzip/Sodium Debug : 50 → 6 lignes de diagnostic, 44 anciennes règles non applicables écartées, même JSON octet pour octet (SHA 0b3499f8f32800bd91316fb3444d7bf4c5edcd4b6e3e3839fa771fddc8b60dda), 8,76 → 8,68 s (aucun gain de temps significatif revendiqué). Qualification 01/01/2027 05:11 (Paris), SDK 4d1262e : Theora/libzip auparavant refusées au stade additif, maintenant arguments CMake/pkg-config Debug et Release générés après preuve statique. L’archive locale libzip est reconnue par le champ source du verrou authentifié ; son empreinte reste obligatoire. Les liaisons C/C++/CMake des trois préfixes Theora/libzip/Sodium réussissent dans les deux profils, neuf manifestes actifs inchangés. Aucun fournisseur reconstruit, aucune exécution console. Relevés sur SDK 8bf362e : 19,92 s et 18,37 s
avant, 15,52 s après (15 à 22 % de temps en moins), 88 familles,
221 paquets et 1 510 433 245 octets logiques, zéro erreur.
Rapport JSON identique octet pour octet :
SHA-256 `69cf8471ca69407684286699d2036a25a2e3cdcb17e1b6ee5bc55e9e0807ee51`.
Vingt tests hôte, dont altération du manifeste, du catalogue et d'un
fichier après réutilisation. Aucun build ni nouvel export.

Pour intégrer un composant facultatif, la commande
`./ps4-kit info "$SDK" --provider xxhash` affiche le préfixe et les
fichiers CMake/pkg-config attestés, pour Debug et Release séparément.
Utiliser le répertoire du fichier `xxHashConfig.cmake` dans `-DxxHash_DIR=...`
ou celui de `libxxhash.pc` dans le chemin de recherche pkg-config isolé
du consommateur. Le format `--json` expose `prefix`,
`cmake_config_files` et `pkg_config_files` ; aucune configuration n'est
chargée ni exécutée. L’identité SDK reste indiquée : des chemins vérifiés
ne constituent pas une preuve de compatibilité inter-SDK ou d'exécution cible.
Aucun choix de version ou de profil implicite. Relevé réel : 70 fichiers
CMake et 97 métadonnées pkg-config attestés, 31 familles/66 paquets,
SDK 368109b inchangé et aucune erreur.

### 🌐 Consommer cURL 8.22

```bash
./ps4-kit info "$SDK" --provider libcurl-8-22 --cmake-args debug
./ps4-kit info "$SDK" --provider libcurl-8-22 --pkg-config-args release
```

La qualification utilise le reçu de construction existant de `port --ensure`,
relié aux archives actives et aux véritables entrées (source, recettes, SDK,
OpenSSL, Zstd, Brotli, nghttp2 et IDNA). Le SDK d'origine de l'archive reste
celui du reçu ; l'argument de liaison vise le SDK actif. L'outil de conversion
OELF historique n'est pas exigé pour une liaison consommateur. Les répertoires
CMake/pkg-config sont fournis ensemble, aucune copie ni reconstruction.
Sur SDK 58fe9b6, les deux profils cURL sont réutilisables (`relink_required`),
21 modules pkg-config attestés, commandes statiques vérifiées en ~5,5 s,
alors que seul l’en-tête JPEG non consommé a changé. Quatre nouveaux ELF
liés avec les archives actives via pkg-config et CMake (Debug 23 166 992
octets, Release 10 164 624), sans appel réseau ni exécution PS4.

### 🔍 Rechercher une bibliothèque installée

```bash
./ps4-kit info "$SDK" --find ffmpeg
./ps4-kit info "$SDK" --find nfs --json
```

La recherche ignore la casse et sélectionne uniquement les familles locales dont
le nom contient le terme. Les versions et chemins actifs correspondants sont vérifiés
comme avec `--provider` ; ni installation, téléchargement, compilation, ni total
global. Les familles correspondantes sans préfixe `active` restent explicitement
non vérifiées, et les redirections sont refusées. Choisir ensuite la famille exacte
avec `--provider` pour obtenir les arguments CMake ou pkg-config. Une recherche
sans résultat n’est pas une preuve d’absence dans les sources du Kit.

Relevé hôte sur SDK 619c536 : `ffmpeg` affiche FFmpeg riche 9.1 D/R et le nom
historique `ffmpeg` hors disposition active (~2,5 s) ; `nfs` affiche libnfs 5.0.2
D/H/R et `libnfs` hors disposition active (~0,4 s). Aucun cache ni reconstruction.
24 tests hôte, dont absence de résultat, redirection et famille invalide isolée.

### 🗜️ Consommer BZip2, XZ et Zstd indépendamment

`info` fournit désormais les arguments des trois codecs de compression
déjà présents dans les préfixes actifs, individuellement ou ensemble :

~~~bash
./ps4-kit info "$SDK" --provider bzip2 --provider liblzma --provider zstd --cmake-args debug
./ps4-kit info "$SDK" --provider bzip2 --provider liblzma --provider zstd --pkg-config-args release
~~~

| Fournisseur | Version | Cible CMake | Module pkg-config |
|---|---|---|---|
| bzip2 | 1.0.8 | BZip2::BZip2 | bzip2 |
| liblzma | 5.8.5 | liblzma::liblzma | liblzma |
| zstd | 1.6.0 | zstd::libzstd_static | libzstd |

La qualification réutilise le [verrou de fermeture exact](../toolchain/libzip.lock.json)
déjà attesté, sans exiger libzip ni les deux autres codecs installés.
La preuve de compatibilité du SDK est exacte ou additive ; le chemin
actif, le manifeste complet, le profil, l'archive statique et la version
sont contrôlés. L'identité de fabrication historique n'est pas modifiée.
Un paquet divergent ou un SDK dont la compatibilité n'est pas démontrée
reste refusé. Aucun SDK ou fournisseur n'est reconstruit.

🟢 #886 : 29 tests hôte, 12 ELF liés/inspectés avec les archives actives
exactes (3 codecs × Debug/Release × CMake/pkg-config), deuxième build
Ninja sans travail. SDK 8bf362e intact. Reproduire avec
`python3 -B toolchain/test-sdk-info-compression.py "$SDK" "$WORKSPACE"` ;
sorties temporaires retirées automatiquement. ⚪ Aucun test réel PS4.

### 📏 Taille des composants actifs

`info` expose également la **taille logique des fichiers attestés**, en
octets (`logical_bytes`) et en Mio dans le rapport humain. Le SDK inclut
son manifeste, chaque famille inclut ses manifestes individuels et
éventuels manifestes extérieurs ; les paquets exposent leur propre taille.
`--all-providers --json` fournit `active_logical_bytes` uniquement si
toutes les familles actives ont été vérifiées (`null` sinon, statut non nul).
Les tailles par chemin sont additionnées, sans déduire une occupation
physique lorsque des fichiers sont partagés ou compressés. Les builds,
archives source, caches, candidats, versions historiques, VHDX et espace
Windows ne sont pas inclus ; aucun scan supplémentaire de ces dossiers.

Relevé 30/12/2026, 17:34, SDK 368109b : 118 922 177 octets SDK,
867 555 303 octets pour 31 familles/66 paquets actifs, total logique
986 477 480 octets. Aucun fournisseur refusé, aucun fichier supprimé.

### 📁 Repérer les préfixes hors disposition active

Le JSON complet contient aussi provider_families_without_active : les noms
des répertoires frères ps4-kit-* sans entrée active, et non leur contenu.
Ce sont des dispositions anciennes, des recettes non promues ou d'autres
installations possibles ; ne pas en conclure que les bibliothèques sont
inutilisées, absentes ou à supprimer. Une famille redirigée est refusée
sans suivre son chemin ; le total active_logical_bytes reste alors null.
Les fichiers ne correspondant pas à une famille sont ignorés.

Relevé de référence à 20:10 : 43 familles actives, 87 paquets vérifiés,
44 autres noms sans active ; total logique actif 1 210 979 601 octets,
SDK 368109b inchangé. Le rapport info ne parcourt pas les fichiers
hors active et ne les déclare ni inutiles ni incompatibles. Leur
migration doit partir des consommateurs et des manifestes réels.

### 🎧 Fermetures multimédia qualifiées

La provenance du paquet et sa compatibilité consommateur sont distinctes.
Pour Xiph, AVIF decode, WebP, TIFF core/riche, la paire de polices riche et FlatBuffers, `info` réutilise les
validateurs spécifiques du Kit, sur les préfixes actifs, plutôt que
d'exiger un marqueur générique absent. Les deux profils D/R exposent
`consumer_qualification` (état, manifeste SDK courant, paramètres de
fermeture) dans le JSON d'inventaire. L'identité de fabrication reste
inchangée ; une preuve absente ou divergente refuse la génération des
arguments, même si les inventaires sont lisibles.

~~~bash
./ps4-kit info "$SDK" --provider xiph --provider libavif-decode \
  --provider libwebp --provider libtiff --cmake-args debug
./ps4-kit info "$SDK" --provider xiph --provider libavif-decode \
  --provider libwebp --provider libtiff --pkg-config-args release
~~~

CMake : paramètres de racines Xiph/AVIF/TIFF et choix decode/core/riche
générés en plus des répertoires CONFIG, aucune recopie manuelle. Pour
pkg-config, ajouter les modules voulus (par exemple `--cflags --libs
libtiff-4 libavif libwebpdemux` ou `opusfile vorbisfile vorbisenc flac`) ;
les fichiers .pc des dépendances attestées sont inclus. Un même fichier
sélectionné deux fois est dédupliqué, deux préfixes concurrents refusés.
Pour LERC et libdeflate, sélectionner `--provider libtiff-rich` **à la place**
de `--provider libtiff` (mêmes modules TIFF, fermetures incompatibles).
Le témoin `test-sdk-info-consumers.py --rich` vérifie quatre ELF
images avec les archives supplémentaires.
Pour le texte, sélectionner `--provider freetype-rich`. Le contrat
consommateur #826 génère les racines bzip2, PNG, Brotli, zlib, HarfBuzz
et `FREETYPE_FEATURE_PROFILE=rich-final`. Les deux CONFIG finaux
`Freetype_DIR` et `harfbuzz_DIR` proviennent uniquement du paquet
FreeType final : la configuration HarfBuzz interne au bootstrap est
écartée explicitement. Les options PC incluent les deux fournisseurs et
les fichiers .pc attestés des dépendances, par exemple `freetype2
harfbuzz-vector harfbuzz-raster harfbuzz-subset` ; grouper les archives
statiques pour le cycle FreeType/HarfBuzz. [Témoin
D/R](../toolchain/test-sdk-info-fonts.py) : quatre ELF et dix archives
exactes par liaison, zéro recompilation au second Ninja. 17 tests
d'inventaire, aucun PKG ni exécution PS4.

Pour FlatBuffers, sélectionner `--provider flatbuffers` (26.12.11)
**ou** `--provider flatbuffers-piers` (23.3.3). L'inventaire vérifie
les manifestes hôte/cible, le générateur et les en-têtes identiques
sans exécuter de programme. Les arguments CMake fixent la racine
hôte, son manifeste et la configuration cible. Les arguments
pkg-config donnent les modules `flatbuffers` et
`flatbuffers-headers` : aucun parser ni archive cible. Les deux
versions simultanées sont refusées. En-têtes seulement : pas de
binaire de runtime à relier au SDK de fabrication ; le SDK courant
est vérifié sans épinglage artificiel. [Témoin #836](../toolchain/test-flatbuffers-info.py) :
huit ELF D/R (CMake et PC), deuxième Ninja zéro travail, aucun
parser hôte lié.

Les sources du projet et `find_package(... EXACT CONFIG REQUIRED)`
restent à écrire normalement.

🟢 Qualification #820 : huit ELF Debug/Release, images et audio via
CMake et commandes pkg-config produites, dix archives d'images et sept
archives d'audio aux chemins exacts, sections contrôlées ; deuxième Ninja
zéro travail. [Témoin](../toolchain/test-sdk-info-consumers.py), 16 tests
hôte de l'inventaire. Aucun fournisseur reconstruit ni PKG.
Instantané du 31/12/2026 à 04:03 (Paris), SDK 368109b :
75 familles actives, 181 paquets, 1 376 016 936 octets logiques SDK
compris, zéro erreur.
Aucune exécution PS4 revendiquée.

## 🚀 Créer une application indépendante

Depuis le checkout du Kit, créer un répertoire neuf (le parent doit déjà exister) :

    ./ps4-kit new MonApp /chemin/projets/MonApp
    cd /chemin/projets/MonApp
    export PS4_KIT_SDK=/chemin/export
    cmake --preset debug
    cmake --build --preset debug

Le modèle mixte C/C++ reste le défaut. Pour ne générer que le langage nécessaire, ajouter au même appel :

    ./ps4-kit new MonAppC /chemin/projets/MonAppC --language c
    ./ps4-kit new MonAppCpp /chemin/projets/MonAppCpp --language cpp

Le projet comprend CMake, uniquement les sources du langage choisi, des presets Debug et Release, la notice MIT du modèle et un .gitignore. Il référence le SDK externe par PS4_KIT_SDK : aucun téléchargement, SDK copié ou chemin personnel. Le mode Release ne crée build/release que si demandé explicitement ; le SDK exige des dossiers distincts par mode. Refus explicite des destinations existantes, redirigées ou situées dans un export SDK.

Qualification du modèle indépendant sur LLVM 23.1.8 et SDK 34ef602 : trois actions C/C++/liaison en Debug, trois en Release, puis aucun travail Ninja dans les deux profils. ELF x86-64 inspectés ; aucun PKG, aucune exécution sur PS4. Le dossier temporaire de qualification a été retiré. Le 01/01/2027, SDK fa594a5 / LLVM 23.1.8 : les deux modèles C seul et C++ seul ont produit quatre ELF x86-64 D/R ; deux actions par profil puis aucun travail Ninja. Quatre tests de génération hôte réussis ; dossiers temporaires retirés.

### 🧩 Exemple : fournisseurs dans une même application


Le modèle fournit aussi les presets de construction : cmake --build --preset debug
ou cmake --build --preset release. Les fichiers de configuration restent au sein
des fournisseurs actifs et ne sont pas copiés dans l’application.

Ajouter au CMakeLists.txt (après la déclaration de ps4_app) :

~~~cmake
find_package(tomlplusplus 3.5.3 EXACT CONFIG REQUIRED)
find_package(xxHash 0.8.4 EXACT CONFIG REQUIRED)
target_link_libraries(ps4_app PRIVATE tomlplusplus::tomlplusplus xxHash::xxhash)
~~~

La sélection exacte des configurations CMake d'un profil peut être
générée sans écrire dans le SDK ni exécuter de code fournisseur :

```bash
./ps4-kit info "$PS4_KIT_SDK" --provider tomlplusplus --provider xxhash --cmake-args debug
./ps4-kit info "$PS4_KIT_SDK" --provider tomlplusplus --provider xxhash --cmake-args release
```

Recopier les arguments imprimés dans la commande `cmake --preset`.
Pour automatiser, ajouter `--json` : le champ `args` est une liste
d'arguments destinée à un appel direct de CMake (sans évaluation du shell).
Le rapport contient le manifeste SDK exact, les manifestes, versions et
profils sélectionnés. Les familles doivent être explicites. Une configuration
absente ou ambiguë, un profil hôte ou un paquet binaire dont le SDK diffère
ou n'est pas enregistré sont refusés en l'absence d'une qualification consommateur explicite ; il n'y a pas de sélection implicite
d'une autre version. Les en-têtes `common` attestés restent partagés.
Les paquets historiques non enregistrés nécessitent leur qualification
explicite avant intégration ; l'option ne remplace ni `find_package(... EXACT)`
ni les tests de liaison.

Exemple de chemins actifs frères du SDK, en Debug :

~~~bash
cmake --preset debug \
  -Dtomlplusplus_DIR="$PS4_KIT_SDK-tomlplusplus/active/common" \
  -DxxHash_DIR="$PS4_KIT_SDK-xxhash/active/debug/lib/cmake/xxHash"
cmake --build --preset debug
~~~

En Release, remplacer les deux occurrences de debug par release ; le profil
common de toml++ ne change pas. Les chemins CMake exacts évitent de mélanger les
profils ou les bibliothèques hôte. Qualification combinée sur SDK 368109b :
ELF Debug 2 951 584 octets et Release 1 855 696 octets, symbole XXH64 réellement
lié, aucun travail Ninja au second passage. Nouvelle qualification du
2026-12-30 21:05 (#737) : la commande génère directement les trois chemins de
toml++ 3.5.3 (common), xxHash 0.8.4 et libyuv 2000 (D/R), C/C++ lié
avec les symboles XXH64 et I420ToNV12. Debug 4 417 120 octets, Release
2 480 760 octets, second Ninja sans action dans les deux profils.
Les treize tests de l'inventaire incluent les refus d'ambiguïté,
de profil, d'identité et de redirection. Script réutilisable
`toolchain/test-app-providers.py` ; projet temporaire propre et supprimé
après qualification, aucun PKG ni exécution console.


### 🧰 Consommer sans CMake : pkg-config isolé

Pour un Makefile ou un build direct C/C++, le Kit peut préparer la commande
de consultation statique du profil demandé :

~~~bash
./ps4-kit info "$PS4_KIT_SDK" --provider xxhash --provider libyuv --pkg-config-args debug
./ps4-kit info "$PS4_KIT_SDK" --provider xxhash --provider libyuv --pkg-config-args release
~~~

Recopier la commande affichée et y ajouter `--cflags --libs libxxhash libyuv`.
Avec `--json`, transmettre directement le tableau `args` et ces quatre
arguments à un exécuteur de processus, sans évaluation du shell.
Le rapport fournit aussi `search_dirs`, `modules` et les manifestes des
paquets sélectionnés. La commande n'exécute pas pkg-config, n'installe
rien et ne copie aucun SDK.

L'exécution de la commande préparée part d'un environnement vide
(`env -i`) ; seuls les répertoires attestés du SDK et des fournisseurs
sélectionnés alimentent PKG_CONFIG_LIBDIR. Les variables de recherche
de l'hôte ne sont pas héritées. Un profil hôte, un binaire associé à un
autre SDK sans qualification consommateur, une métadonnée absente, redirigée ou un module présent dans
deux préfixes différents sont refusés ; sélectionner explicitement les dépendances
supplémentaires si une fermeture statique les exige. Une bibliothèque
sans fichier .pc peut utiliser la voie CMake ci-dessus. Il ne s'agit pas
d'une validation automatique de tous les drapeaux produits par les
métadonnées d'un fournisseur : vérifier version et carte de lien.

🟢 Qualification #739 sur le SDK actif 368109b : 14 tests d'inventaire,
dont sélection D/R et common, profils incompatibles, ambiguïté,
absence, redirection et chemins à séparateurs interdits. Le
[témoin mixte C/C++](../toolchain/test-app-pkg-config.py) compile par
les drivers du SDK avec les drapeaux réellement émis, vérifie les
archives actives dans la carte de lien, les symboles XXH64/I420ToNV12
et la cohérence des tables ELF. Un module hôte synthétique est
effectivement trouvé par pkg-config ordinaire puis refusé par la
commande isolée, même avec les variables de l'hôte préremplies.
ELF bruts Debug 2 321 200 octets, Release 1 440 880 octets ;
aucun OELF, PKG, test console, réexport SDK ou cache persistant.

## 🩺 Diagnostiquer son environnement

Lancer ./ps4-kit doctor : les outils du PATH et l'export actif sont
contrôlés automatiquement (même résolution que info : chemin explicite,
puis PS4_KIT_SDK, puis ~/dev/toolchains/ps4-kit). La version LLVM réellement
attestée est utilisée ; aucun SDK ancien choisi en secours. Sur une machine
sans export installé, le diagnostic outils seul reste possible ; demander
explicitement ./ps4-kit doctor --tools-only pour ignorer l'export.
Le JSON expose sdk_path et sdk_verified. Un chemin explicite ou une
variable PS4_KIT_SDK invalide sont des erreurs, jamais ignorés.
Le rapport `--json` permet d'intégrer ce contrôle dans un script. Code de
sortie 0 : prérequis disponibles ; 1 : outil manquant, inaccessible ou version
incompatible ou capacité disque demandée non qualifiée ; 2 : SDK, verrou
ou arguments invalides. Rien n'est installé ou compilé.
Ce diagnostic ne remplace ni `check`, ni un build, ni un essai sur PS4. Le 01/01/2027, SDK d08ee22 : douze outils conformes, même SHA pour doctor et info ; outils seuls et chemin explicitement invalide vérifiés. 35 tests hôte (27 info, 8 doctor).

**Préflight espace disque (#852).** Mesurer avant un chantier lourd sans
créer le dossier ni réserver un verrou :

```bash
./ps4-kit doctor "$SDK" --build-dir "$PWD/build/debug" --peak-gb 45 --json
```

Le budget pic est explicite en Go décimaux ; la marge de 5 Go et les
seuils hôte du garde sont réutilisés, pas redéfinis. Le JSON distingue le
plus proche parent existant, le volume, la capacité libre hôte/WSL,
`capacity_ok`, `refused`, `unknown`, avertissement et `reservation:false`.
`toolchain_ready` décrit les outils seuls ; `ready` inclut la mesure
demandée. TMPDIR doit être accessible et appartenir au même volume.
Le vrai garde revérifie sous verrou avant toute écriture ; ce diagnostic
ne vaut jamais admission de build. Sur BENJAMIN-PC, 31/12/2026 :
budget 45 Go + marge 5 Go, hôte 722,93 Go et WSL 866,76 Go libres,
garde installé détecté, résultat positif et destination toujours absente.
Sept tests du diagnostic, dont cas faibles capacités/inconnue/volume
distinct. Aucune modification système.


Si les outils LLVM sont absents du PATH, mais que l'installation
voisine `llvm-<version>/bin` du SDK existe, doctor vérifie les huit
outils (dont nm et objdump) à cet emplacement et affiche une commande d'activation
copiable. Le PATH du terminal n'est jamais modifié ; le résultat
principal garde le code 1 tant que le diagnostic courant échoue.
Le champ JSON `llvm_path_hint` distingue un candidat vérifié,
un candidat incomplet/divergent, ou aucune suggestion. Un répertoire
ou outil redirigé hors de cet emplacement est refusé ; d'autres
prérequis manquants demeurent visibles.

🟢 #750 : cinq tests de diagnostic, dont chemins avec espaces,
absence, version divergente et redirection. Vérification réelle avec
le SDK 368109b : PATH minimal Linux sans LLVM → code 1, suggestion
LLVM 23.1.8 vérifiée ; après ajout explicite du chemin dans un
environnement de test → 10 outils conformes, code 0. Aucun outil
installé, aucun SDK ou shell utilisateur modifié.


## Premier exécutable

Un export contient les bibliothèques et en-têtes cibles. [Produire un export](sdk-llvm22.md) si nécessaire. Depuis la racine du kit, indiquer son chemin absolu.

```bash
SDK=/chemin/export
./ps4-kit verify --output "$SDK"
cmake -G Ninja -S samples/hello-orbis -B build/hello \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build build/hello
llvm-readelf-23 -h build/hello/hello
```

| Besoin | Intégration |
|---|---|
| C et C++ | Reprendre le [CMakeLists.txt](../samples/hello-orbis/CMakeLists.txt) et remplacer les sources |
| EGL et GLES | Lier la cible `PS4Kit::Graphics` et inclure `<ps4-kit/window.h>` pour le contrat de fenêtre native |
| Vérifier le kit | `./ps4-kit check "$SDK"` compile aussi la [sonde EGL](../gpu/egl-probe.c) |

Le résultat est un ELF Orbis. Son édition de liens ne vérifie ni le rendu ni le démarrage sur console. Utiliser un dossier de compilation neuf pour migrer et distinct par export/mode. PS4 Kit emploie un `wchar_t` de 16 bits et requiert des dépendances compatibles avec cette ABI.

## 🧩 Fonctionnalités

- **Chaîne de compilation** : Clang et libc++ 23.1.8 sur le runtime C OpenOrbis (musl), avec `-march=btver2` pour le processeur AMD Jaguar. Fichier CMake de toolchain et couche de compatibilité des en-têtes libc.
- **Runtime** : tas dlmalloc avec verrous, arènes par thread et tas de débordement ; E/S standard thread-safe ; couche fichiers avec appels `*at`, répertoire courant et normalisation des chemins ; DNS, interface facultative de partages SMB/NFS sous `/net` (non active par défaut ; le fournisseur NFS reste non promu) ; piles de threads à allocation différée ; priorités par nom, ordonnancement round-robin et protection contre la famine.
- **Diagnostics** : journal de crash, profileur par échantillonnage, profileur des fonctions chaudes, dumps de threads et état noyau des threads. Chaque diagnostic peut être désactivé.
- **Vulkan** : Mesa 26.0.8 avec RADV pour le GPU PS4 (GCN 1.1, Liverpool), patches PS4 et swapchain Vulkan sur VideoOut.
- **Direct3D** : Direct3D 12 via vkd3d avec swapchain DXGI sur VideoOut ; `D3DCompile` alimenté par du bytecode Microsoft ; sous-ensemble expérimental Direct3D 9.
- **Packaging** : génération de `eboot.bin` et de paquets `.pkg`, avec transfert FTP vers la console.

> [!NOTE]
> Une fonctionnalité présente dans le dépôt n'est pas nécessairement qualifiée sur matériel. Distinguer compilation, liaison, exécution locale et validation sur PS4.

Pour lire des nombres sans dépendre de la locale, le fournisseur header-only
[fast_float 9.0.2](fournisseurs.md#-fast_float-902--lecture-numérique-c) utilise
la cible CMake amont `FastFloat::fast_float`. Sélectionner la fermeture
commune par `./ps4-kit info "$SDK" --provider fast-float --cmake-args debug` ;
même préfixe pour Release, aucune archive supplémentaire à relier.

## 📦 Qualifier un fournisseur facultatif

### 📥 Récupérer la source exacte

Les sources à archive unique enregistrées peuvent être consultées sans réseau :

```bash
./ps4-kit source --list
./ps4-kit source --list --json
```

Le catalogue lit les verrous existants (nom, version, URL, SHA-256), distingue
`source + port` des recettes disposant seulement de la commande de source,
et n'effectue ni installation ni compilation. Les sources peuvent ensuite
être vérifiées sans réseau, ou récupérées uniquement si l'archive est absente
et que `--download` a été demandé :

```bash
archive=$(./ps4-kit source utf8proc --archive "$HOME/dev/archives/utf8proc-2.12.0.tar.gz" --download)
./ps4-kit port utf8proc --sdk "$SDK" --archive "$archive" --output "$CANDIDATE"
```

Le dossier parent doit déjà exister. Une archive locale identique est
réutilisée même avec `--download` ; un fichier différent ou redirigé est
refusé et conservé. L'URL provient uniquement du verrou de source
du composant. HTTPS et les redirections officielles autorisées,
plafond de 256 Mio, délai borné et SHA-256 sont vérifiés avant publication
atomique sans écrasement (garde disque commun si installé). Aucun fichier
source n'est extrait ou exécuté par cette commande, aucun cache
supplémentaire ; les ports à plusieurs archives, dont Xiph, gardent leurs
procédures et verrous actuels.

Relevé hôte : 41 sources à archive unique (19 commandes de port associées,
22 sources de recettes existantes), catalogue JSON en ~0,07 s. Les archives
locales JPEG XL 0.13.0 et libdvbpsi 1.3.3 sont attestées en ~0,07 s chacune,
sans téléchargement ni modification de leurs dates. Dix tests hôte.

### 🔧 Qualifier le port

`./ps4-kit port --help` liste les composants pris en charge. Pour json-c,
Libconfig, Libsamplerate, LibYAML ou xxHash, la même commande prépare un candidat
avec les recettes et verrous existants :

```bash
./ps4-kit port libyaml --sdk "$SDK" --archive "$LIBYAML_ARCHIVE" --output "$CANDIDATE"
```

Utiliser le nom du composant (`json-c`, `libconfig`, `libsamplerate`,
`libyaml`, `xxhash`, `highway`, `libyuv`, `qrcodegen`, `utf8proc`, `libcbor`, `qoi`, `meshoptimizer`) et son archive attestée (voir [les fiches des fournisseurs](fournisseurs.md)).
Avant toute extraction, ce parcours vérifie l'export SDK, l'identité LLVM
du verrou de la recette, les huit outils LLVM exacts, les prérequis hôtes
et le SHA-256 de l'archive. Si seuls des outils LLVM manquent du PATH,
il peut sélectionner le répertoire voisin exact vérifié de l'export
(`llvm-<version>/bin`) pour le seul processus du port, avec un message
explicite. Un outil présent mais incompatible, un répertoire redirigé
ou un autre prérequis absent est refusé ; aucun écrasement du PATH du
terminal ni téléchargement automatique. L'ajout ne masque pas les outils
hôtes déjà sélectionnés.

```bash
./ps4-kit port libyaml --sdk "$SDK" --archive "$LIBYAML_ARCHIVE" --output "$CANDIDATE" --check-only
```

`--check-only` s'arrête après ces contrôles sans écriture ni réservation
du budget disque. Le garde disque reste obligatoire pour la qualification
réelle, qui revalide les sources et l'export dans les recettes.
🟢 #773 : contrôle réel de libcbor sur SDK 368109b avec PATH Linux minimal
(sélection LLVM 23.1.8 voisin) puis PATH explicite, sans créer le candidat.

Le garde disque existant réserve le budget de travail : aucun dossier du SDK
actif n'est modifié. La sortie doit être nouvelle, hors SDK, et son parent
doit déjà exister. Les tests hôte C/C++ et les liaisons Orbis Debug/Release
sont exécutés par la recette ; le résultat est un candidat, pas une promotion.
La procédure est indépendante de tout projet consommateur.

Les composants uniquement composés d'en-têtes peuvent partager
un seul profil `common` attesté, sans archives natives à dupliquer. Earcut suit ce parcours C++17/20 :
  `./ps4-kit port earcut --archive "$ARCHIVE" --output "$CANDIDATE/common"`.
GLM, toml++, Earcut et fast_float acceptent également `--check-only` : la source régulière
non redirigée, son empreinte verrouillée, le contenu des métadonnées et la
destination sont vérifiés en mémoire sans créer de dossier ni réserver de
budget disque. Le résultat distingue un cache exact d'une installation neuve.
Une installation neuve passe par le garde disque commun ; un cache exact
est réutilisé sans écriture. Source modifiée, lien symbolique, cache divergent
ou destination SDK sont refusés. Aucun LLVM ni compilation n'est nécessaire
pour préparer ces paquets d'en-têtes ; la qualification C/C++ reste distincte.
Voir [toml++ 3.5.3](fournisseurs.md#-toml-353--configuration-toml-header-only)
pour le paquet commun, CMake et qualification C++17/20. `info` affiche
ce profil sans supposer la compatibilité avec un autre SDK.

## 📐 GLM 1.0.3 en C++17 et C++20

Ce composant facultatif du Kit fournit les vecteurs, matrices et quaternions de [GLM](https://github.com/g-truc/glm/releases/tag/1.0.3). Le Kit utilise l’option MIT et conserve la notice complète dans `licenses/glm/copying.txt`. Conserver cette notice à la redistribution.

Depuis le dépôt, définir `SDK` avec le chemin absolu de l’export SDK vérifié et consulter le fournisseur actif (un seul paquet pour les deux profils et l'hôte).

```bash
./ps4-kit info "$SDK" --provider glm
port="$(dirname "$SDK")/ps4-kit-glm/active/common"
PS4_KIT_MODE=debug cmake -S samples/glm -B build/glm -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_STANDARD=20 -DGLM_PORT="$port"
cmake --build build/glm
```

Dans une application, sélectionner ce seul préfixe :

```cmake
find_package(glm 1.0.3 EXACT CONFIG REQUIRED PATHS "${GLM_PORT}"
  NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(mon_application PRIVATE glm::glm)
```

Le [verrou](../toolchain/glm.lock.json) identifie le tag officiel 1.0.3 (commit 8d1fd52e), SHA du ZIP, 430 en-têtes et SHA de la notice MIT. Le paquet header-only est unique pour hôte/Debug/Release ; il contient `glmConfig.cmake`, une version CMake exacte, `lib/pkgconfig/glm.pc` sans bibliothèque, le profil et le manifeste `share/glm-artifacts.sha256`. Vérifier le manifeste avant consommation (`cd "$port" && sha256sum -c share/glm-artifacts.sha256`), son identité et l'inventaire exact. Pour préparer le fournisseur sur un autre poste, la [recette](../toolchain/install-port.py) vérifie le SHA256 du [ZIP officiel](https://github.com/g-truc/glm/releases/download/1.0.3/glm-1.0.3.zip) avant extraction ; utiliser ps4-kit port glm --archive <ZIP> --output <préfixe neuf>, puis qualifier et promouvoir le profil commun. Ne pas reconstruire un paquet actif exact. Aucun fichier dans le SDK, aucun retag. Les en-têtes ne nécessitent aucune archive binaire.

La [sonde](../toolchain/test-port-glm.sh) prend en arguments le SDK, le ZIP et le chemin de create-fself. Elle vérifie C++17/C++20, CMake exact et PC hôte, translation, rotation, quaternion et projection, liaisons Orbis D/R et relocation. Qualification WSL sur SDK c9cef58, paquet recette 5ce8d877, manifeste SHA256 `abe851825061edfebb554eb433d6d513461bb1f5690fecd32c5c4fafa3d7da82` (436 entrées, 437 fichiers avec manifeste). Préfixe immuable commun ; refus d'une autre version, archive incorrecte, cache altéré et destination SDK. Aucune exécution sur console.

🟢 Promotion et consommation réelle (#724, 30/12/2026, 19:54) :
fabrication 5ce8d877 (PR #565), copie exacte des 437 fichiers vers
`active/common`, manifeste inchangé. Avec SDK 368109b et LLVM 23.1.8
l'exemple C++17 et C++20 s'exécute sur hôte et lie en Debug/Release
(ELF Orbis inspectés) ; six seconds passages Ninja sans travail.
En C++20, Debug 856 872 octets, SHA256
`a5145c5ecd433488097b8a5c2a08bd4b2b625797ce7ec59e8a73843d1bacfd29` ;
Release 762 976 octets,
`fffdfdaee4c96f0a95f179aaa221702d513cd3d61e02c5075e258e960e1109ad`.
Le temporaire de qualification a été retiré. Après contrôle de
1 101 métadonnées et dépôts concernés, l'ancienne copie exacte
(2 278 336 octets logiques) a été supprimée sous garde ; le paquet
actif reste intégralement vérifié. Aucun SDK reconstruit, aucun PKG
ni essai PS4.

## Limites de Direct3D 9

Le sous-ensemble [Direct3D 9](../gpu/ps4_d3d9.h) est **expérimental et
facultatif**. Il expose un rendu 2D en coordonnées écran, pas toute l’API.

| Appel | Contrat actuel |
| --- | --- |
| `Clear` | `D3DCLEAR_TARGET` uniquement ; un effacement combiné avec la profondeur est refusé sans modifier la couleur. |
| `SetRenderState` | Profondeur désactivée et pas de culling. Découpage rectangle et mélange alpha disponibles selon le contrat ci-dessous. |
| `SetTransform` | Renvoie `D3DERR_INVALIDCALL` ; les sommets sont déjà exprimés en coordonnées écran. |
| `SetFVF` | Exige `XYZRHW\|DIFFUSE`, avec ou sans `TEX1`. |
| `SetTexture` | Étage 0 uniquement ; chaque dessin utilise la texture sélectionnée lors de son enregistrement, pas celle active au moment de `Present`. |

`Present` peut être réessayé après `D3DERR_WASSTILLDRAWING` : aucune image n’a
été acquise. Une autre erreur Vulkan renvoie `D3DERR_DEVICELOST` et arrête
la présentation de cette instance ; la couche ne recrée pas le swapchain.
Les sémaphores de présentation sont associés aux images, pas aux slots CPU,
et le slot ne peut être réécrit qu’après la fin du travail GPU correspondant.

Le découpage est désactivé par défaut (plein écran). Avec l’état
`D3DRS_SCISSORTESTENABLE`, la boîte non vide réglée par `D3D9_SetScissorRect`
est conservée par dessin 2D ; ses bords droit et bas sont exclusifs.
Un rectangle invalide ne modifie pas le dernier réglage. Le module refuse
explicitement `Clear` si le découpage actif ne couvre pas toute la cible.
Voir le [contrat Direct3D 9](https://learn.microsoft.com/en-us/windows/win32/direct3d9/scissor-test)
et la [commande Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdSetScissor.html).

Le mélange est désactivé par défaut. Si le format linéaire de présentation
le permet, le client peut choisir ONE ou SRCALPHA en source, ZERO ou
INVSRCALPHA en destination. Chaque dessin conserve les facteurs et
l’activation en vigueur. L’opération additive applique les mêmes facteurs
à la couleur et à l’alpha ; pas de mélange alpha séparé. En l’absence
de capacité Vulkan, l’activation est refusée.
Voir [Alpha Direct3D 9](https://learn.microsoft.com/en-us/windows/win32/direct3d9/render-target-alpha)
et [mélange Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineColorBlendAttachmentState.html).

Une texture `X8R8G8B8` est échantillonnée avec un alpha de 1, même si
son octet X vaut zéro. Une texture `A8R8G8B8` conserve celui fourni
par le client. Le réglage est fait dans la vue Vulkan, sans conversion
des pixels ([formats Direct3D](https://learn.microsoft.com/en-us/windows/desktop/direct3d9/d3dformat),
[composantes des vues Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkComponentSwizzle.html)).

Un lien réussi ne démontre ni l’affichage ni la compatibilité complète.
Suivre la validation de la présentation dans [#91](https://github.com/Nabouna32/ps4-kit/issues/91).

## 🗂️ Organisation

| Chemin | Contenu |
|---|---|
| `$SDK/cmake/ps4-kit.cmake` | Compilation des applications et conversion eboot |
| `toolchain/` | Fabrication et vérification de l’export |
| `runtime/` | Runtime et API publiques `ps4_kit.h`, `ps4_kit_diag.h`, `ps4_kit_io.h` |
| `gpu/` | Mesa/vkd3d, patches Mesa, WSI Vulkan et couches Direct3D |
| `scripts/` | Préparation du build, packaging, transfert, crash logs et profilage |
| `samples/` | Tests console et modèles de portage |
| `docs/` | Contrats, guides, retours d'expérience et preuves |

Voir [l'index documentaire](README.md).

## 🚀 Préparer et construire

Depuis la racine du dépôt :

```bash
export SDK=/chemin/absolu/vers/export
./ps4-kit verify --output "$SDK"
cmake -S samples/d3d9-test -B build/d3d9-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/d3d9-debug
bash samples/kit-test/build.sh Release build/kit-release
bash samples/mic-test/build.sh Debug build/mic-debug
```

Utiliser un dossier distinct par export et mode. Les scripts impriment le chemin du PKG. Conserver le dossier pour retrouver les symboles ELF et OELF. Vérifier le paquet avec `pkg_validate` avant tout transfert autorisé. Aucun transfert automatique.

## 🔌 Intégrer une application

```cmake
cmake_minimum_required(VERSION 3.20)
project(app C CXX)
add_executable(app main.cpp)
ps4_kit_link_mesa(app)
ps4_kit_app(app)
```

Pour le rendu Mesa, PS4Kit::Graphics (également utilisé par ps4_kit_link_mesa) ajoute automatiquement les fournisseurs EGL compat et Zink cache guard installés avec le Kit. Voir [compatibilité Mesa](../gpu/orbis-egl-compat/README.md). Une application sans graphique ne dépend pas de ces fournisseurs ; aucune deuxième liaison manuelle dans une application CMake.

Les wrappers fichiers `*at` ne garantissent pas le [confinement relatif à un descripteur](volumes.md#-ouverture-relative-et-confinement).

Le runtime de base et le démarrage sont automatiques. Utiliser `ps4_kit_add_eboot(app)` seul pour une conversion minimale. `ps4_kit_app` ajoute les extensions de fichiers, réseau et diagnostics puis demande cette conversion. Pour les partages, définir PS4_KIT_NETFS=ON et PS4_KIT_NETFS_PREFIX sur le préfixe Orbis contenant les en-têtes et archives de libsmb2 et libnfs. Sans ce choix, les partages sont désactivés. Le fournisseur SMB2 est qualifié hors console ; le fournisseur NFS et l’option NETFS combinée restent à qualifier ([#301](https://github.com/Nabouna32/PS4-Kit/issues/301)). Ne pas confondre présence de l’interface et fonctionnement matériel.

Omettre la ligne Mesa pour un rendu CPU. Pour D3D9 ou D3D12, la remplacer par `ps4_kit_link_d3d9(app)` ou `ps4_kit_link_vkd3d(app)`. Ces fonctions utilisent la Mesa du Kit. La construction de modules dynamiques avec crtlib.o reste hors du contrat des exécutables.

### 📂 Chemins du paquet en contexte privilégié

Les applications gardent leurs noms logiques `/app0/...`. Le runtime fichier commun, lié dans `kit-core.o` avec ses options de `link-wraps.txt`, vérifie d’abord `/app0/eboot.bin`. Si cette racine n’existe pas dans le processus, il demande au noyau le chemin du fichier exécutable avec `KERN_PROC_PATHNAME`, vérifie que le chemin désigne bien `eboot.bin` et un dossier lisible, puis remplace uniquement le préfixe exact `/app0` par le dossier du paquet trouvé. Cela couvre `open`, `stat`, `lstat` et les appels `*at` qui passent par le runtime. Les drivers standard `ps4-kit-cc` et `ps4-kit-c++` le lient automatiquement ; un lien manuel doit inclure `kit-core.o` et `link-wraps.txt`.

Si le noyau ne fournit pas un chemin valide, le wrapper conserve le comportement et l’erreur d’origine. Il ne modifie ni les droits du processus ni les chemins `/data` ou USB. La disponibilité et la valeur de `KERN_PROC_PATHNAME` dans le contexte Orbis privilégié restent à qualifier sur console ; les tests hôte du remplacement de préfixe ne valent pas preuve console.

## 🎨 VKD3D

La recette optionnelle vérifie les empreintes des [sources WineHQ 2.1](https://dl.winehq.org/vkd3d/source/vkd3d-2.1.tar.xz) et des en-têtes SPIR-V Ubuntu. Elle extrait les fichiers localement, sans installation système. Bison 3.8.2 et Flex 2.6.4 génèrent les analyseurs. Conserver les obligations LGPL de VKD3D, notamment pour la liaison statique, avant toute diffusion.

```bash
apt-get download spirv-headers=1.6.1+1.4.341.0-1
export SPIRV_DEB="$PWD/spirv-headers_1.6.1+1.4.341.0-1_all.deb"
export VKD3D_TARBALL=/chemin/vkd3d-2.1.tar.xz
export PS4_KIT_MODE=debug
bash gpu/build-vkd3d.sh "$PWD/build/vkd3d-debug"
cmake -S samples/d3d12-test -B build/d3d12-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug \
  -DPS4_VKD3D_BUILD="$PWD/build/vkd3d-debug"
cmake --build build/d3d12-debug
```

Le test D3D12 valide la liaison et la conversion. Il ne dessine aucune image.

[Produire le SDK](sdk-llvm22.md) · [Compiler une application](#premier-exécutable)

## 🎧 Audio Xiph statique H/D/R

La recette unique [Xiph](../toolchain/install-xiph.py) conserve les cinq sources stables [verrouillées](../toolchain/xiph.lock.json) : Ogg 1.3.6, Vorbis 1.3.7, Opus 1.6.1, Opusfile 0.12 et FLAC 1.5.0. SHA-256 publiés par Xiph et Opus et notices exactes contrôlés. Opusfile a uniquement le parcours local/mémoire (symboles de client URL absents dans les trois profils). FLAC C et C++ avec Ogg, Opus encode/décode float et dispatch SIMD amont ; DRED/OSCE/Deep PLC non qualifiés désactivés explicitement. Les programmes amont sont exclus. Télécharger les cinq archives depuis [Xiph](https://downloads.xiph.org/releases/) en conservant leur nom dans un dossier commun.

```bash
./ps4-kit port xiph --mode "$MODE" --sdk "$SDK" --archives "$ARCHIVES" --output "$PORTS"
python3 -B toolchain/package-xiph.py --mode "$MODE" --sdk "$SDK" --archives "$ARCHIVES" --cache "$PORTS" --output "$PREFIX"
toolchain/test-xiph-export.sh "$MODE" "$SDK" "$PREFIX" "$CREATE_FSELF"
```

MODE vaut host/debug/release. Le défaut historique reste Debug. Le cache vérifie les sources, notices, identité SDK/profil, dépendances et contenu de chaque produit ; l'export appelle le même préparateur, ne recompile pas les produits intègres et produit cinq sous-préfixes avec PC/CMake, notices et manifestes, sans dépendance de chemin au cache. Le préfixe et le SDK doivent rester distincts. Aucune mutation d'un paquet exporté.

### 🧩 Cibles CMake et PC

Depuis un export préparé, sélectionner les cinq racines XIPH_OGG_ROOT, XIPH_VORBIS_ROOT, XIPH_OPUS_ROOT, XIPH_OPUSFILE_ROOT, XIPH_FLAC_ROOT et importer les configurations EXACT depuis les préfixes voulus, sans recherche hôte. Cibles Ogg::ogg, Vorbis::vorbis/vorbisenc/vorbisfile, Opus::opus, OpusFile::opusfile, FLAC::FLAC/FLAC++. PC ogg, vorbis, vorbisenc, vorbisfile, opus, opusfile, flac et flac++ avec --static et répertoire de recherche fermé. Profil/manifestes de dépendances contrôlés par les configs ; runtime C++ de l'ABI correspondant propagé pour FLAC++.

Le [module](../toolchain/PS4KitXiph.cmake) sélectionne par défaut le fournisseur actif H/D/R (profil Debug ou Release à la compilation). Il exige la fermeture attestée, sans reconstruire ni chercher sur l’hôte. Après project() et la chaîne Kit :

```cmake
include("${KIT_SOURCE}/toolchain/PS4KitXiph.cmake")
target_link_libraries(mon_application PRIVATE PS4Kit::opusfile PS4Kit::vorbisfile PS4Kit::FLAC)
```

Autres cibles PS4Kit::ogg, PS4Kit::opus, PS4Kit::vorbis, PS4Kit::vorbisenc et PS4Kit::FLAC++. Pour qualifier explicitement une fermeture, utiliser `XIPH_PROVIDER_PREFIX` (préfixe du profil). Pour produire depuis les sources, fournir ensemble `XIPH_ARCHIVES` et `XIPH_PORTS` absolus ; ce parcours explicite appelle le préparateur historique. Une fermeture manquante ou divergente est refusée. Le [témoin](../toolchain/test-xiph-audio.c) utilise huit archives réparties dans les cinq composants et le [témoin FLAC++](../toolchain/test-xiph-flacxx.cpp) la fermeture C++.

### 🧪 Qualification et identités

Hôte : signal de référence 440 Hz, aucun contenu tiers. Opus/Ogg 985 octets, 3528 échantillons, lookahead312, tags/seek exacts ; Vorbis/Ogg 4139 octets, 3840 échantillons, tags et seek ; FLAC natif/Ogg 1502/1600 octets, PCM 3840 échantillons bit à bit ; FLAC++ mémoire 132 octets, verify encodeur actif. C/C++/CMake 5/5 par profil initial et export permanent reproduit, manifestes identiques à deux emplacements ; dix OELF D/R par phase. Mauvais profil refusé. Cache historique Debug, module Release et SDL2_mixer Debug vérifiés (liaison/segments, notices et refus, pas de rendu audio). Aucun test réel PS4 ni accès fichier utilisateur.

Export de référence construit sous `ps4-kit-xiph/497fd748f4c8b6dfb1feda637c366ade3f2d1750`, SDK1bec123. Le même ensemble est relocalisé sous `ps4-kit-xiph/active/{host,debug,release}/{ogg,vorbis,opus,opusfile,flac}` (#814) :

| Composant | Hôte | Debug | Release |
|---|---|---|---|
| ogg | `2723ee4900149fa2509fb68fec8e151e880cd5ddcb63e5aca6906643d84e1210` | `a2f8657596a51a6aab5418ad4adc6be854efc61d321427087878520aa9316885` | `a6b78e7ad74947dfc1240475c7c50fc33497bbf29f522a2c1a7aac6cdea8f78b` |
| vorbis | `1a411a3868b24f33861bab3e4c4f847312edd4c3bc0c47c52f88334f85545a1d` | `3ffba00a03d8b1aae6161c4d9f9c026d2c598611c1176e7a4cfabc44b83df932` | `553c595f42fa4c3961e97759ca5f000e601fa71df39313171edf681c5a1b794d` |
| opus | `9ad37e1e8b423a2758894f728158ff0994f980c6552b7f975e8e72eec26d6b30` | `5c23329c80ad14699d9f13a1898f257c1538800c3b4543328e1d45092345e8cf` | `1645a3ef0b25b48b99885a6077f98896522a4349ea8489d57e740bc1bc842c0b` |
| opusfile | `7ae101fa5340f272955bddf36c570ff884da1170bb3969e4f186cd5026806812` | `d19d8955ccbd09216a0a29ed308f3f9770021012d7a0a52419bb853257b86a6b` | `3d807866f6bdef4d41a7c71c4a2840a909f4958ee7dc3d0b752ead568bd60d07` |
| flac | `66b3238478fffceb427c494a4b2186181b3395f5e200e536b5c3a55dbef5191e` | `315d0e56b6d712b0c63c00a0cf672225a850b103248bbced7aa734365714e10c` | `47ff40dc517f2c8eebdba5defe0961c83653e366d48a16a40f0fc43cf5652a4e` |

Les SHA-256 restent identiques. La [preuve consommateur](../toolchain/xiph-consumption.lock.json) conserve désormais le contrat ABI réellement attesté (runtime, archive LLVM et archive OpenOrbis), pas un verrou sur le commit ou sur des en-têtes sans rapport. La [preuve historique](../toolchain/avc-sdk-compatibility.json) conserve les 15 manifestes exacts. Le profil de fabrication ne change pas. 216 fichiers, 14 875 156 octets, aucune copie supplémentaire.

🟢 Six ELF D/R : C Xiph, C++ FLAC++ et SDL2_mixer, fermeture statique exacte, sections dynamiques vérifiées, aucun travail sur seconde construction. Relance locale : `python3 -B toolchain/test-xiph-active.py "$SDK" "$MIXER_ARCHIVE" "$WORK"` (sous garde disque). ⚪ Exécution PS4 dans la [grille permanente](a-tester.md).

🟢 01/01/2027 : la fermeture Xiph active refusait artificiellement
le SDK 2c4dab5. La référence additive 8bf362e est attestée par reconstruction
du manifeste historique 368109b : même contrat ABI que 9e86c29.
Avec SDK 9e86c29 (ac23dffc), les 216 fichiers actifs sont acceptés sans
reconstruction ; quatre véritables liaisons C Xiph et C++ FLAC++ D/R
avec les archives exactes passent (ELF SHA a43e4f33, ac2896ba, 2505533a,
c2451801). Les tests refusent un vrai changement de contrat ABI et une
fermeture modifiée. Les consommateurs continuent leurs liaisons réelles.

## 🎙️ libopusenc statique 0.3

Encodeur haut niveau Ogg Opus : dernière version officielle publiée par Xiph (section développement, 3 janvier 2026), [source et notice verrouillées](../toolchain/libopusenc.lock.json), dépendance Opus 1.6.1 [exacte](#-audio-xiph-statique-hdr) H/D/R. Aucun codec Opus dupliqué. Le paquet conserve les six seuls objets ELF de l'encodeur ; libtool imbriquait à tort une archive libopus.a avec le chemin absolu dans DEPS_LIBS, corrigé en utilisant la racine -L exacte et -lopus, PC/CMake ferment ensuite la liaison. Assertions conservées avec chemins source remappés, aucun chemin de build H/Release. Les exemples et docs générées ne sont pas compilés. Opusfile local sert uniquement de témoin indépendant en lecture.

```bash
toolchain/build-libopusenc.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT" "$OPUS_PREFIX"
toolchain/package-libopusenc.sh "$MODE" "$OUT"
toolchain/test-libopusenc.sh "$MODE" "$SDK" "$OUT/prefix" "$XIPH_PREFIX" "$CREATE_FSELF"
```

PC `libopusenc` 0.3 et `opus = 1.6.1` avec `--static`. CMake `OpusEnc::opusenc` CONFIG EXACT avec `OPUSENC_OPUS_ROOT` absolue ; vérification profil, manifeste Opus exact et archive. Le numéro de série du flux Ogg peut être choisi explicitement (non cryptographique). Hôte : callbacks float et pull PCM16 sur signal de référence 440 Hz, chacun 1839 octets, 3840 échantillons relus, série1004/1005, commentaire Unicode, seek et fermeture callback exactement une fois. H/D/R C/C++/CMake 3/3 après déplacement de fermeture Opus/Ogg/Opusfile et permanent, six OELF D/R par phase, mauvais profil et mauvais fournisseur refusés. Aucun accès utilisateur, aucune exécution PS4 réelle ni validation des parcours fichier ou multiplexage arbitraire.

Paquet permanent `ps4-kit-libopusenc/df6540e339ea117116cdeec2815aa3f632ca7c7e/{host,debug,release}`, 11 fichiers par profil ; manifestes H `86ba1379b4d9184a75fb7173449601fc8e018b94503af6c04881dea013615de4`, D `9a0eb93bb1ac05c8c34a93206585e947f1c4a9e7e18e83f2bd3f856acfcd0449`, R `dbfb7aab8ef45c0aaff3108cc55fe0bb9b57fe837f1bfee89dcd24adeb8077c5`. Aucun ancien fournisseur/SDK modifié.

**Sélection active (#848).** Les empreintes Opus 1.6.1 H/D/R du verrou
libopusenc correspondent exactement à celles du fournisseur Xiph actif.
Le contrat consommateur vérifie en plus la fermeture Xiph complète
avec le SDK LLVM 23.1.8 courant, sans réétiqueter les archives fabriquées
historiquement avec LLVM22. Les 9 témoins H/D/R C/C++/CMake du 31/12/2026
sont réussis, dont six OELF inspectés ; sur hôte les deux parcours donnent
1 839 octets et 3 840 échantillons relus, séries 1004 et 1005, fermeture
callback une fois. Le signal est synthétique, sans audio tiers.
L'option `--qualify-consumer-sdk` impose le Xiph actif et l'identité Opus
exacte ; le mode historique n'est pas réétiqueté.

Après promotion attestée, les arguments consommateurs incluent
automatiquement la racine Opus et sa métadonnée PC :

```bash
./ps4-kit info "$SDK" --provider libopusenc --cmake-args debug
./ps4-kit info "$SDK" --provider libopusenc --pkg-config-args debug
```

🟢 01/01/2027 : libopusenc reconstruit en H/D/R sur SDK 9e86c29, source
officielle 408391 octets SHA f616d3af conservée sans duplicat. Marqueur
SDK absent en hôte, ac23dffc en D/R ; fermeture Opus exacte réellement
consommée (pas la valeur d'un verrou de source). Tests C/C++/CMake 3/3
par profil, marqueurs H ab0aefa5, D f758ec48, R 9a076a7d. Les trois actifs
sont inchangés et leur résolution avec le SDK actuel passe également.
Stage temporaire retiré ; --elf-only vérifie le lien sans conversion.
Aucun test PS4.

Pas de seconde copie d'Opus ; ajouter explicitement `--provider xiph`
lorsqu'une application utilise également Opusfile, Ogg ou FLAC.
Aucun moteur Kodi modifié, aucun essai console.

## 🎛️ SoXR statique 0.1.3 — conversion PCM

[Fournisseur facultatif générique](../toolchain/build-soxr.sh), [archive SourceForge officielle](../toolchain/soxr.lock.json), dernier tag stable observé 0.1.3 (commit `945b592b70470e29f917f4de89b4281fbbd540c0`). SHA-256 de l'archive téléchargée épinglé, notices LGPL-2.1-or-later, PFFFT/FFTPACK et Ooura préservées ; aucune signature source publiée vérifiée. Respecter les obligations applicables de reliaison en statique et notices. Aucun programme, audio tiers ou wrapper libsamplerate concurrent.

Profil PIC LLVM22, C99, 32/64 bits constant-rate scalaire et SIMD, variable-rate float32, FFT PFFFT et haute précision. Baseline compilée sans AVX/AVX2, AVX1 limitée aux trois objets `cr64s`, `pffft64s`, `util64s` ; [audit des instructions](../toolchain/check-soxr-simd.py) et vérification de configuration. L'[adaptation](../toolchain/soxr-0.1.3-simd-dispatch.patch) interdit à l'environnement de forcer des capacités SIMD non établies (CPU et XGETBV amont), initialise les accumulateurs et compile en C99 (les avertissements de compilation initiaux disparaissent). OpenMP, trace développeur, LSR et FFmpeg externe désactivés ; pas de fournisseur concurrent.

```bash
toolchain/build-soxr.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-soxr.sh "$MODE" "$OUT"
toolchain/test-soxr.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
PKG_CONFIG_LIBDIR="$OUT/prefix/lib/pkgconfig" pkg-config --static --cflags --libs soxr
```

CMake : `find_package(soxr 0.1.3 EXACT CONFIG REQUIRED PATHS "$SOXR_PREFIX" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` et `soxr::soxr`, fermeture libm, refus profils et archive différente. Fabrication historique SDK 1bec123 ; les nouvelles constructions attestent le SDK sélectionné, sans retag des paquets existants.

### 🧪 Qualification

WSL le 28 décembre 2026 : H/D/R V2 RC0 sans avertissement de compilation, 16 objets statiques et trois AVX isolés. Hôte C/C++/CMake 3/3 deux fois (choix SIMD automatique et restriction scalaire). VHQ flux 4410→4800 échantillons, sinus diagnostic 1 kHz amplitude 0,5 : erreur centrale maximale 8,094e-10, flush complet et silence exact après clear. HQ impulsion stéréo 4800→4410 : pic index 2205, amplitude 0,8790122–0,8790123, énergie 0,8020921–0,8020923 et canal droit nul. Variable-rate 4096→2984 trames, transition ratio 1→2 sur 128 sorties, signal DC 0,25 conservé à ±0,002 hors bords, aucun clip. Deux refus CMake de profils établis. D/R six OELF par phase, H/D/R 9/9 puis répétition depuis paquets relocalisés et six reliaisons D/R distinctes avec le candidat c9cef58 (test compatible ; manifeste de construction intact).

Paquet permanent `ps4-kit-soxr/f4d7eea267c793befd8c1d235a68ac3f9607b3bd/{host,debug,release}`, manifestes H `b066aa9dd7d005d38f63a7aa30464ac198f44c752af671d871c4beeb4141db83`, D `a7484b37d8dabf944e5c6454ee904fbdd0235e6424548d106256d83bd6d850b0`, R `3c2c9f42f68e1b99ec92ce610697804a3632290940645f1643d88ec21d295032`. Ni exécution PS4 réelle, ni preuve de cadence ou de prise en charge des registres AVX par Orbis ; mesurer selon le protocole permanent avant choix d'un traitement consommateur.

## 🎛️ SpeexDSP statique 1.2.1

Traitement audio générique : rééchantillonnage, prétraitement, annulation d'écho et jitter. Dernière version officielle Xiph (2022), [archive, empreintes et licence BSD](../toolchain/speexdsp.lock.json). Quinze commits master après release examinés (refactor/docs/NEON), pas de correctif de sécurité explicite identifié. Profil float, SSE/SSE2, FFT smallft interne et neuf objets, PIC, programmes exclus. Upstream active -O3 en mode SSE, les symboles Debug restent présents ; aucun coût CPU déclaré. Fabrication historique SDK 1bec123 ; fermeture libm uniquement. Ne fournit pas le codec Speex.

~~~bash
toolchain/build-speexdsp.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-speexdsp.sh "$MODE" "$OUT"
toolchain/test-speexdsp.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
~~~

PC speexdsp 1.2.1 avec --static ; CMake find_package(SpeexDSP 1.2.1 EXACT CONFIG REQUIRED), cible SpeexDSP::speexdsp ; profil et archive vérifiés. Hôte C/C++/CMake 3/3 : silence float et PCM16 exact, 480→160 échantillons 48→16 kHz, impulsion isolée pic 0,30733332 (tolérance 0,0001) et 40 échantillons de latence filtre ; 20 trames silencieuses prétraitement et écho exactes ; deux paquets jitter réordonnés. D/R six OELF conformes ; relocalisation H/D/R et mauvais profil refusé. Ni efficacité acoustique d'annulation d'écho, ni réseau, ni performance matérielle ni exécution console testés.

Paquet permanent ps4-kit-speexdsp/974627033cafe0849017a3699e6ba2ed84f9c301/{host,debug,release}. SHA des manifestes H : 87d7d91b49427ffc08c19b6db04367db3931d76d2e307312fd594247282fdebf, D : bc036171a2c18c09e6bd40349611cba3cfbef8dd516fb65a87840d296235049d, R : 121877d15c437094b4a584d7c8fb6b6c9513e27395eeb46603c96c3619b452eb.

## 🎚️ WavPack statique 5.9.0

Codec générique lossless PCM et DSD, profil statique PIC compilé avec threads, ASM x86-64, DSD et décodage historique activés. Aucun programme ni plugin. [Archive officielle, empreinte et licence BSD 3 clauses](../toolchain/wavpack.lock.json) ; conserver COPYING/AUTHORS. La release GitHub officielle publie le SHA-256 du tar.xz (pas de signature détachée annoncée). Fabrication historique SDK 1bec123, fermeture Threads et libm ; aucune mutation du SDK partagé.

~~~bash
toolchain/build-wavpack.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-wavpack.sh "$MODE" "$OUT"
toolchain/test-wavpack.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
~~~

PC wavpack 5.9.0 avec --static ; CMake find_package(WavPack 5.9.0 EXACT CONFIG REQUIRED) et cible WavPack::WavPack, archive et profil vérifiés. Hôte C/C++/CMake 3/3 : mires déterministes originales stéréo, PCM24 48 kHz 8192 trames exactes sur 50 606 octets compressés ; DSD natif MSB 2,8224 MHz (352 800 octets/s/canal), 8192 trames exactes sur 16 856 octets compressés, 2 workers demandés, seek à 4096 et fermeture callback unique. Entrée vide de données significatives refusée. L'encodeur DSD modifie les paramètres de configuration, le témoin garde la fréquence attendue immuable. D/R 6 OELF conformes ; H/D/R relocalisés et profil incompatible refusé. Legacy <4.0 compilé seulement ; aucune performance SIMD/thread ni exécution PS4 revendiquée.

Paquet permanent ps4-kit-wavpack/4b7b6dbf3a1eb66f8a258da1bc274277f549af45/{host,debug,release}. SHA-256 des manifestes H : 8d5b6453cf4ec024e5e214ee78e4c6e3ec4cfcd88d93310d03c07ee1375569d7, D : 8ea490d00d9410660f263f39df7355a325264d2112d7b54302f91218001be92a, R : 8373115cc214a0acd81d58ff4549ade51c2d41b83a0d50008de1d34c559d1ac7.

### 🧪 Trois recettes audio avec le SDK courant

01/01/2027 06:48 (Europe/Paris) : neuf constructions neuves H/D/R et
témoins C/C++/CMake avec le SDK 1359fbc (manifeste 5f3a5d70).
Les marqueurs D/R attestent la fabrication réelle, absents en hôte.
Sources, licences, caractéristiques SIMD/PCM/DSD et variantes conservées.
Les trois archives officielles ont été récupérées une fois puis vérifiées
contre leurs verrous de source.

| Fournisseur | Archive (octets) | Manifestes H / D / R |
| --- | ---: | --- |
| SoXR | 94 384 | ec704ccc / 975615cf / b3efd85b |
| SpeexDSP | 922 584 | 73997dea / ad1e78f6 / dc7da5bd |
| WavPack | 812 996 | a7e61147 / faacf4d2 / 52ba0a16 |

Le profil SoXR conserve le contrôle de ses seize objets et l'AVX limitée
aux objets de dispatch attendus ; les témoins hôte fonctionnent aussi en
scalaire. Les neuf fournisseurs actifs sont inchangés et les stages
temporaires supprimés. --elf-only contrôle les liens cibles sans conversion.
Aucun essai PS4 ni promotion des nouvelles archives.

## 🎶 libmpg123 statique 1.34.1

Décodeur MPEG audio (couches I/II/III), statique PIC, sans programmes, sortie audio, modules ni réseau. [Source officielle et verrou](../toolchain/mpg123.lock.json), signature détachée conforme à l'empreinte publiée ; licence LGPL 2.1, notices COPYING/AUTHORS à conserver et obligations de reliaison à respecter. Fabrication historique CMake 4.5.1, Clang 22, SDK 1bec123 ; les nouvelles constructions utilisent le SDK sélectionné. L'API complète inclut chemins/fichiers POSIX et callbacks ; le profil portable amont 1.34.1 omet à tort lfs_wrap.c alors que mpg123_open64 référence INT123_wrap_open, ce qui empêche la liaison. Aucune rustine ni stub.

~~~bash
toolchain/build-mpg123.sh "$MODE" "$SDK" "$ARCHIVE" "$OUT"
toolchain/package-mpg123.sh "$MODE" "$OUT"
toolchain/test-mpg123.sh "$MODE" "$SDK" "$OUT/prefix" "$CREATE_FSELF"
~~~

PC : libmpg123 1.34.1 avec --static ; CMake : find_package(MPG123 1.34.1 EXACT CONFIG REQUIRED), cible MPG123::libmpg123, profil et archive vérifiés. Dépendance libm ; aucun changement du SDK ni de SDL2_mixer/FFmpeg. Hôte : C/C++/CMake 3/3, décodage de la mire silencieuse originale en mémoire, 48 kHz mono PCM16, exactement 19 200 octets (9600 échantillons), crête 0. Debug/Release : 6 OELF C/C++/CMake contrôlés. Mêmes résultats après relocalisation, mauvais profil refusé. Ni lecture fichier ni décodage réel sur console ni performances SIMD ne sont déclarés validés.

Paquet permanent ps4-kit-mpg123/adb7e8d2d02c1ecfafaa6fc71063cf34f554a44f/{host,debug,release}. SHA-256 des manifestes H : 82edd7042dfe643eddaa80d44efe23a015822a62379ebbef03cc4833ff91afc1, D : e85615d4fe8a10d597de2a6c3a4b44f0fe1c23bba5ca80c1dd8bd8bfa6fd603c, R : df9ad759eed623e3bb55fce9dae24e19cc3b41a2ca9878a2f5d3762404dbb03d.

🟢 01/01/2027 06:40 (Europe/Paris) : trois nouvelles constructions H/D/R et
témoins C/C++/CMake avec SDK e2be4b6 (manifeste 54c2013e), Clang 23.1.8.
Source officielle 1 141 694 octets vérifiée SHA-256 e96ff1978a60511fa2e23c06bcd056d81f57e2a11de7d3dcbbaca71975fcb0ad, conservée une fois.
Manifestes H f5a6aca9, D d428ac4b, R a3125fe8 ; marqueur d'origine D/R exact
et absent en hôte. API complète, modes et licence inchangés. Le témoin
--elf-only vérifie le lien sans conversion ; trois fournisseurs actifs
identiques et stages temporaires supprimés. Pas d'essai PS4.


### 📦 Fournisseurs audio actifs (#844)

MPG123 1.34.1 et WavPack 5.9.0 sont qualifiés avec le SDK consommateur
actif LLVM 23.1.8, sans changer l'identité historique de fabrication.
18/18 témoins H/D/R C/C++/CMake, douze OELF inspectés, hôte MP3 original
silencieux 19 200 octets PCM exacts et WavPack 8192 trames PCM/DSD
exactes, seek et fermeture corrects. Aucun rebuild des deux bibliothèques.

Après fusion, promotion sous garde vers
`ps4-kit-mpg123/active/<mode>` et `ps4-kit-wavpack/active/<mode>`.
Le [verrou consommateur](../toolchain/codec-active-providers.json) distingue
le SDK actuel des paquets source ; l'ancien mode strict des témoins reste
disponible. Arguments directs CMake et pkg-config :

```bash
./ps4-kit info "$SDK" --provider mpg123 --provider wavpack --cmake-args debug
./ps4-kit info "$SDK" --provider mpg123 --provider wavpack --pkg-config-args debug
```

Cibles `MPG123::libmpg123` et `WavPack::WavPack` ; modules
`libmpg123` et `wavpack`. Les obligations LGPL de reliaison pour MPG123
restent applicables. Aucun moteur du Kodi officiel remplacé, aucune
lecture console, DSD matériel ou cadence revendiquée.

## 🎛️ Traitements PCM SoXR et SpeexDSP — sélection active (#846)

SoXR 0.1.3 et SpeexDSP 1.2.1 conservent leurs fabrications historiques
LLVM22 ; aucun changement de provenance, de version ni de licence.
Leur contrat consommateur distinct atteste le SDK actuel LLVM 23.1.8
(SHA-256 du manifeste `ed6ed04e3ed6ec98acf866ccb0e7e2abbc27dfc99d31aa6f41feaba0f57b84d4`).
Les inventaires H/D/R ci-dessus et le verrou source doivent correspondre
exactement ; un préfixe étranger ou un SDK différent est refusé.

Qualification des paquets existants le 31/12/2026 : 18/18 témoins
C/C++/CMake dont 12 OELF Debug/Release inspectés, six exécutables hôtes
exécutés. SoXR : 44,1→48 kHz (4 410→4 800 échantillons, erreur VHQ
< 8,1e-10), impulsion stéréo (canal droit silencieux), ratio variable,
tests SIMD et scalaire. SpeexDSP : 480→160 échantillons, pic 0,30733332,
latence 40 échantillons, 20 trames silencieuses exactes et jitter
réordonné. Aucun fichier audio tiers utilisé.
Sélection stable après promotion attestée :

```bash
./ps4-kit info "$SDK" --provider soxr --provider speexdsp --cmake-args debug
./ps4-kit info "$SDK" --provider soxr --provider speexdsp --pkg-config-args debug
```

Cibles CMake `soxr::soxr`, `SpeexDSP::speexdsp` ; modules pkg-config
`soxr`, `speexdsp`. Les obligations LGPL de SoXR restent applicables.
Ces fournisseurs sont facultatifs : aucun moteur de Kodi n'est remplacé.
Aucune mesure de cadence, d'annulation d'écho réelle ou validation PS4.

## 🎵 SDL2_mixer 2.8.2

Le fournisseur Xiph actif est sélectionné automatiquement ; fournir `SDL_MIXER_ARCHIVE` avec le chemin absolu du [tar.gz officiel](https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.2/SDL2_mixer-2.8.2.tar.gz). La [recette](../toolchain/prepare-mixer.py) contrôle son empreinte et conserve les fichiers nécessaires dans le dossier de compilation.

```cmake
include("${KIT_SOURCE}/toolchain/PS4KitMixer.cmake")
target_link_libraries(mon_application PRIVATE PS4Kit::SDL2_mixer)
```

Les profils Debug et Release statiques utilisent SDL2 moderne et Xiph actifs du Kit pour WAV, Vorbis, Opus, FLAC et MP3. Il exclut MIDI et MOD. Redistribuer les notices Xiph ainsi que les fichiers SDL2_mixer.txt (zlib) et minimp3.txt (CC0) du dossier licenses produit par CMake.

Pour tester la [sonde](../samples/mixer/main.c), lancer `bash toolchain/test-mixer.sh "$SDK" "$ARCHIVES" "$PORTS" "$SDL_MIXER_ARCHIVE"` avec create-fself dans le PATH. La liaison et la conversion Orbis ne qualifient pas le rendu sonore sur console.

## 🔎 Attestation des fournisseurs indépendante du checkout (#1038)

Le Kit exporte un outil hôte ps4-kit-provider-info, avec sa propre empreinte dans le manifeste vérifié du SDK. Il n'est ni un compilateur ni une entrée des bibliothèques statiques. Il exécute la commande info officielle à partir d'une archive temporaire du commit origin/main du dépôt source Kit, même si ce checkout est sur une autre branche ou contient du travail non commité. L'identité de l'archive Git (PAX), le type des entrées, la référence main et le manifeste SDK sont contrôlés, avant de rendre le rapport JSON. Aucun fichier du checkout n'est modifié et aucun second checkout durable n'est créé. Le consommateur vérifie le rapport et les preuves des fournisseurs comme auparavant.

Exemple de commande, SDK actif et dépôt Git source disponibles sur la machine de développement :

~~~sh
"$SDK/bin/ps4-kit-provider-info" --source "$KIT_SOURCE" --sdk "$SDK" \
  --provider taglib --provider ffmpeg-rich --mode debug \
  --expect-manifest-sha256 "$SDK_MANIFEST_SHA256"
~~~

Les familles sont regroupées dans une seule invocation : la source immuable est extraite une fois. Le commit local origin/main doit correspondre à la référence Git récupérée pour le chantier ; l'outil ne contacte pas GitHub et ne modifie pas cette référence. Une modification effective de main ou du manifeste pendant l'attestation reste une erreur visible. Les chemins retournés sont les préfixes actifs vérifiés, pas des chemins de l'instantané temporaire. La classification de transition statique reconnaît précisément ce seul nouvel outil hôte ; elle ne dispense ni des preuves antérieures des archives ni de la nouvelle liaison du consommateur. Aucun test PS4 impliqué.

Preuve de développement #1038 sur le SDK d1ce834 / manifeste c48b4d004f051d8523da428072ae0dd5fec5b022a01dbc324d08691e9db8add8 : depuis la branche feat/1038, la commande groupée a retourné les deux familles TagLib et FFmpeg-rich Debug, identité relink_required, et leurs répertoires pkg-config actifs. Le témoin préalable sur le main propre et son archive a donné des rapports JSON identiques ; taille de l'archive temporaire 10 014 720 octets, sans téléchargement. Huit tests de l'outil couvrent branche divergente et fichier local modifié, lien dans l'archive, mauvaise racine, manifeste incorrect avant/pendant, référence main absente/modifiée et rapport invalide. Vingt tests de transition statique réussissent, notamment l'ajout ou la modification de cet outil hôte sans présumer une compatibilité pour un autre exécutable. Export #1039 réellement promu : main 7a70de3c174b73a91b494c186f83f1960927d80e, manifeste 955126a6783faf947995520df142e918aa1c632e8776e8b2017315cab6af513f, helper SHA-256 1955dfaff6a797a9afc8b9cf129275dbc25c4953954ed03639d8eb083619ed37, 2 956 fichiers conservés et un ajouté. Preuve consommateur VLC #238 : qualification groupée, liaison Orbis réussie, configuration Autotools conservée à l’octet près et avec les mêmes dates, archives FFmpeg conservées. Voir [preuve #1038](https://github.com/Nabouna32/PS4-Kit/issues/1038#issuecomment-8294856452). Aucun rebuild automatique d'application.
