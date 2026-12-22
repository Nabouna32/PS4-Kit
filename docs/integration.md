# Intégrer PS4 Kit

> Version : 1.15 | Dernière mise à jour : 2026-12-22 23:18 (Europe/Paris)

[Accueil](../README.md) · [Guides](README.md)

## 🧩 Fonctionnalités

- **Chaîne de compilation** : Clang 22 et libc++ 22 sur le runtime C OpenOrbis (musl), avec `-march=btver2` pour le processeur AMD Jaguar. Fichier CMake de toolchain et couche de compatibilité des en-têtes libc.
- **Runtime** : tas dlmalloc avec verrous, arènes par thread et tas de débordement ; E/S standard thread-safe ; couche fichiers avec appels `*at`, répertoire courant et normalisation des chemins ; DNS, partages SMB/NFS sous `/net` ; piles de threads à allocation différée ; priorités par nom, ordonnancement round-robin et protection contre la famine.
- **Diagnostics** : journal de crash, profileur par échantillonnage, profileur des fonctions chaudes, dumps de threads et état noyau des threads. Chaque diagnostic peut être désactivé.
- **Vulkan** : Mesa 26.0.8 avec RADV pour le GPU PS4 (GCN 1.1, Liverpool), patches PS4 et swapchain Vulkan sur VideoOut.
- **Direct3D** : Direct3D 12 via vkd3d avec swapchain DXGI sur VideoOut ; `D3DCompile` alimenté par du bytecode Microsoft ; sous-ensemble expérimental Direct3D 9.
- **Packaging** : génération de `eboot.bin` et de paquets `.pkg`, avec transfert FTP vers la console.

> [!NOTE]
> Une fonctionnalité présente dans le dépôt n'est pas nécessairement qualifiée sur matériel. Distinguer compilation, liaison, exécution locale et validation sur PS4.

## 📐 GLM 1.0.3 en C++17 et C++20

Ce composant facultatif du Kit fournit les vecteurs, matrices et quaternions de [GLM](https://github.com/g-truc/glm/releases/tag/1.0.3). Le Kit utilise l’option MIT et conserve la notice complète dans `licenses/glm/copying.txt`. Conserver cette notice à la redistribution.

Depuis le dépôt, définir `SDK` avec le chemin absolu de l’export LLVM 22. Placer [le ZIP officiel](https://github.com/g-truc/glm/releases/download/1.0.3/glm-1.0.3.zip) dans le cache indiqué. La [recette](../toolchain/install-port.py) vérifie le SHA-256 avant extraction.

```bash
archive="$HOME/.cache/ps4-kit/glm-1.0.3.zip"
port="$HOME/.cache/ps4-kit/ports/glm-1.0.3"
./ps4-kit port glm --archive "$archive" --output "$port"
PS4_KIT_MODE=debug cmake -S samples/glm -B build/glm -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_STANDARD=20 -DGLM_PORT="$port"
cmake --build build/glm
```

Dans une application, inclure `include("${GLM_PORT}/glmConfig.cmake")` puis utiliser `target_link_libraries(mon_application PRIVATE glm::glm)`. Seules les cibles qui le demandent voient les en-têtes. L’installation préserve le manifeste du SDK. Un second passage contrôle les fichiers sans les réécrire et refuse une destination altérée.

La [sonde](../toolchain/test-port-glm.sh) prend en arguments le SDK, le ZIP et le chemin de create-fself. Elle exécute les calculs sur hôte, lie en Debug pour Orbis, vérifie les segments et les refus. Aucune exécution sur console.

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

## 🖥️ Prérequis

- **Hôte** : Linux ou WSL 2. Construire dans le système de fichiers Linux de WSL est nettement plus rapide que sur un lecteur Windows.
- **Paquets** : définir OPENORBIS sur les ressources 0.5.4 et PKGTOOL sur la commande de packaging compatible. Ajouter create-fself au PATH.
- **Outils** : Clang/LLD/LLVM 22.1.2, CMake, Ninja, `glslangValidator` et Python 3. Mesa requiert aussi Meson, Mako et PyYAML.
- **Console** : PS4 compatible homebrew avec serveur FTP. Port par défaut : 2121 ; réglage par `PS4_FTP_PORT`.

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

Le runtime de base et le démarrage sont automatiques. Utiliser `ps4_kit_add_eboot(app)` seul pour une conversion minimale. `ps4_kit_app` ajoute les extensions de fichiers, réseau et diagnostics puis demande cette conversion. Pour les partages, définir PS4_KIT_NETFS=ON et PS4_KIT_NETFS_PREFIX sur le préfixe Orbis contenant les en-têtes et archives de libsmb2 et libnfs. Sans ce choix, les partages sont désactivés.

Omettre la ligne Mesa pour un rendu CPU. Pour D3D9 ou D3D12, la remplacer par `ps4_kit_link_d3d9(app)` ou `ps4_kit_link_vkd3d(app)`. Ces fonctions utilisent la Mesa du Kit. La construction de modules dynamiques avec crtlib.o reste hors du contrat des exécutables.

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

[Produire le SDK](sdk-llvm22.md) · [Compiler une application](profil-llvm22.md)

## 🎧 Audio Xiph en Debug

Télécharger les cinq archives du [verrou](../toolchain/xiph.lock.json) depuis [Xiph](https://downloads.xiph.org/releases/) en conservant leurs noms dans un dossier commun. Chaque chemin du verrou est relatif à cette racine. Définir SDK, ARCHIVES et PORTS avec des chemins absolus distincts.

```bash
./ps4-kit port xiph --sdk "$SDK" --archives "$ARCHIVES" --output "$PORTS"
bash toolchain/test-xiph.sh "$SDK" "$ARCHIVES" "$PORTS"
```

La commande vérifie les SHA-256 et affiche les cinq préfixes. La [sonde](../samples/xiph/main.c) utilise les sept archives statiques. Le script de test montre les options de liaison et nécessite create-fself dans le PATH. Il contrôle le cache, la conversion Orbis et deux refus. Aucun décodage sur console n’est qualifié.

Le cache distingue les sources et dépendances de chaque composant. Conserver les notices COPYING et COPYING.Xiph de chaque préfixe lors de la redistribution. Opusfile est limité aux fichiers locaux, FLAC à la bibliothèque C. Les programmes amont sont exclus.

### 🧩 Cibles CMake

Utiliser le [module Xiph](../toolchain/PS4KitXiph.cmake) après `project()` avec la chaîne du Kit. Définir `KIT_SOURCE` sur la racine du dépôt, `XIPH_ARCHIVES` sur le dossier des sources et `XIPH_PORTS` sur le cache dédié. Utiliser des chemins absolus.

```cmake
include("${KIT_SOURCE}/toolchain/PS4KitXiph.cmake")
target_link_libraries(mon_application PRIVATE PS4Kit::opusfile PS4Kit::vorbisfile PS4Kit::FLAC)
```

Le module prépare les cinq composants en Debug. Chaque cible propage ses en-têtes et bibliothèques nécessaires. Les autres cibles disponibles sont `PS4Kit::ogg`, `PS4Kit::opus`, `PS4Kit::vorbis` et `PS4Kit::vorbisenc`. La [sonde CMake](../samples/xiph/CMakeLists.txt) vérifie la liaison. Reconfigurer pour contrôler tout le cache avant une livraison.

## 🎵 SDL2_mixer 2.8.2

Définir les mêmes chemins que pour Xiph et fournir `SDL_MIXER_ARCHIVE` avec le chemin absolu du [tar.gz officiel](https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.2/SDL2_mixer-2.8.2.tar.gz). La [recette](../toolchain/prepare-mixer.py) contrôle son empreinte et conserve les fichiers nécessaires dans le dossier de compilation.

```cmake
include("${KIT_SOURCE}/toolchain/PS4KitMixer.cmake")
target_link_libraries(mon_application PRIVATE PS4Kit::SDL2_mixer)
```

Le profil Debug statique utilise la SDL2 du Kit pour WAV, Vorbis, Opus, FLAC et MP3. Il exclut MIDI et MOD. Redistribuer les notices Xiph ainsi que les fichiers SDL2_mixer.txt (zlib) et minimp3.txt (CC0) du dossier licenses produit par CMake.

Pour tester la [sonde](../samples/mixer/main.c), lancer `bash toolchain/test-mixer.sh "$SDK" "$ARCHIVES" "$PORTS" "$SDL_MIXER_ARCHIVE"` avec create-fself dans le PATH. La liaison et la conversion Orbis ne qualifient pas le rendu sonore sur console.

## 🔌 LibJbc externe (facultatif)

Le module CMake du Kit permet de déclarer une archive Orbis locale et son en-tête
public, fournis par le développeur sous sa responsabilité. Le Kit ne télécharge,
ne copie, ne compile ni ne redistribue libjbc. La révision externe doit être
documentée par le développeur ; les empreintes vérifient l'identité des deux
fichiers, pas leurs droits ni leur ABI.

Après `project()`, avec la toolchain de l’export, fournir quatre paramètres
CMake : `PS4_KIT_LIBJBC_HEADER` (chemin absolu vers `libjbc.h`),
`PS4_KIT_LIBJBC_ARCHIVE` (chemin absolu vers `libjbc.a`), et leurs SHA-256
respectifs `PS4_KIT_LIBJBC_HEADER_SHA256` et
`PS4_KIT_LIBJBC_ARCHIVE_SHA256` en minuscules. Puis :

```cmake
include("${PS4_KIT_ROOT}/cmake/PS4KitLibJbc.cmake")
target_link_libraries(mon_application PRIVATE PS4Kit::LibJbc)
```

Sans inclusion du module, l'application ne dépend pas de libjbc. Ce contrat ne
modifie pas les privilèges du processus et ne garantit pas l'accès USB. Toute
utilisation réelle nécessite une qualification distincte, et aucune
distribution d'un artefact lié n'est autorisée sans droits établis.

La commande `bash toolchain/test-external-libjbc.sh "$SDK"` vérifie la liaison
avec une archive de test Orbis inoffensive et le rejet des fichiers absents ou
altérés, sans prétendre qualifier libjbc.
