# Intégrer PS4 Kit

> Version : 1.9 | Dernière mise à jour : 2026-12-21 03:01 (Europe/Paris)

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
| `ps4-kit.cmake` | Entrées CMake : `ps4_kit_app`, `ps4_kit_link_mesa`, `ps4_kit_link_vkd3d`, `ps4_kit_link_d3d9` |
| `toolchain/` | Toolchain, `env.sh`, couche libc, sysroot et scripts libc++ |
| `runtime/` | Runtime et API publiques `ps4_kit.h`, `ps4_kit_diag.h`, `ps4_kit_io.h` |
| `gpu/` | Mesa/vkd3d, patches Mesa, WSI Vulkan et couches Direct3D |
| `scripts/` | Préparation du build, packaging, transfert, crash logs et profilage |
| `samples/` | Tests console et modèles de portage |
| `docs/` | Contrats, guides, retours d'expérience et preuves |

Voir [l'index documentaire](README.md).

## 🖥️ Prérequis

- **Hôte** : Linux ou WSL 2. Construire dans le système de fichiers Linux de WSL est nettement plus rapide que sur un lecteur Windows.
- **OpenOrbis** : emplacement attendu par défaut : `/opt/pacbrew/ps4/openorbis`. Remplacer avec `OPENORBIS` si nécessaire.
- **Outils** : Clang/LLD/LLVM 22.1.2, CMake, Ninja, `glslangValidator` et Python 3. Mesa requiert aussi Meson, Mako et PyYAML.
- **Console** : PS4 compatible homebrew avec serveur FTP. Port par défaut : 2121 ; réglage par `PS4_FTP_PORT`.

## 🚀 Préparer et construire

Depuis la racine du dépôt :

```bash
export SEED_SYSROOT=/chemin/vers/export
export PSB="$HOME/ps4kit-build"
bash scripts/seed-build-tree.sh
bash gpu/build-mesa.sh
KIT_TEST_VERSION=00.01 bash samples/kit-test/build.sh
```

Le script vérifie [l’export](sdk-llvm22.md) puis le copie dans `$PSB/sysroot`. Choisir un autre dossier PSB si la destination est occupée. Conserver les dépendances applicatives dans un préfixe distinct. Les ports nécessitant des bibliothèques supplémentaires doivent les reconstruire avant la compilation.

Le paquet de test est généré sous `out/`. Le transfert FTP doit être lancé depuis Windows (Git Bash), pas depuis WSL : des transferts envoyés depuis WSL ont déjà été annulés par la console. L'adresse de la console est obligatoire :

```bash
scripts/upload.sh out/PS4Kit-Test-v00.01.pkg <adresse-ip-console>
```

> [!WARNING]
> Le transfert et l'installation sont des opérations réelles. Vérifier le paquet, la cible et la disponibilité de la console. Le script peut remplacer les anciennes versions du même paquet, mais ne touche pas aux paquets des autres applications.

## 🔌 Intégrer PS4 Kit dans un portage

```cmake
include(~/ps4-kit/ps4-kit.cmake)

add_executable(app ...)
ps4_kit_link_mesa(app)   # si l'application utilise Vulkan
ps4_kit_app(app)         # runtime, linker wraps et eboot.bin
```

Configurer avec `-DCMAKE_TOOLCHAIN_FILE=~/ps4-kit/toolchain/ps4-kit-toolchain.cmake`, ou utiliser `ps4_cmake` depuis `toolchain/env.sh`. Les réglages du tas et des diagnostics sont documentés dans les en-têtes du runtime ; les profileurs sont désactivés par défaut.

## 🧰 Compilation

Suivre le [guide de migration](sdk-llvm22.md). Le point d’entrée historique `toolchain/build-libcxx.sh` délègue à `./ps4-kit build-runtime` et requiert un répertoire PSB préparé avec `./ps4-kit prepare`, distinct de celui du port.

[Compiler une application](profil-llvm22.md)
