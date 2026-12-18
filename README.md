# PS4 Kit

> Version : 1.1 | Dernière mise à jour : 2026-12-18 13:52 (Europe/Paris)

PS4 Kit est une base commune pour les portages homebrew sur PS4 : chaîne de compilation, runtime, pilote Vulkan, présentation à l'écran et scripts de packaging. Ces briques sont maintenues ici plutôt que copiées dans chaque portage.

Le projet s'appuie sur la chaîne open source [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain). **Il n'utilise pas le SDK officiel Sony.**

## 📌 État et périmètre

PS4 Kit regroupe des adaptations issues de plusieurs portages. Les notes historiques sous `docs/archive/merge-notes/` conservent la provenance des composants et les paramètres nécessaires aux portages qui migrent.

L'intégration Kodi cible Kodi 22 Piers RC2. LLVM 21 reste le profil historique par défaut ; le candidat Kodi LLVM 22 est isolé et qualifié séparément. Les preuves et limites propres à Kodi sont décrites dans les guides dédiés.

## 🧩 Fonctionnalités

- **Chaîne de compilation** : Clang 21 et libc++ 21 sur le runtime C OpenOrbis (musl), avec `-march=btver2` pour le processeur AMD Jaguar. Fichier CMake de toolchain et couche de compatibilité des en-têtes libc.
- **Runtime** : tas dlmalloc avec verrous, arènes par thread et tas de débordement ; E/S standard thread-safe ; couche fichiers avec appels `*at`, répertoire courant et normalisation des chemins ; DNS, partages SMB/NFS sous `/net` ; piles de threads à allocation différée ; priorités par nom, ordonnancement round-robin et protection contre la famine.
- **Diagnostics** : journal de crash, profileur par échantillonnage, profileur des fonctions chaudes, dumps de threads et état noyau des threads. Chaque diagnostic peut être désactivé.
- **Vulkan** : Mesa 26.0.8 avec RADV pour le GPU PS4 (GCN 1.1, Liverpool), patches PS4 et swapchain Vulkan sur VideoOut.
- **Direct3D** : Direct3D 12 via vkd3d avec swapchain DXGI sur VideoOut ; `D3DCompile` alimenté par du bytecode Microsoft ; sous-ensemble expérimental Direct3D 9.
- **Packaging** : génération de `eboot.bin` et de paquets `.pkg`, avec transfert FTP vers la console.

> [!NOTE]
> Une fonctionnalité présente dans le dépôt n'est pas nécessairement qualifiée sur matériel. Distinguer compilation, liaison, exécution locale et validation sur PS4.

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

Voir [l'index documentaire](docs/README.md).

## 🖥️ Prérequis

- **Hôte** : Linux ou WSL 2. Construire dans le système de fichiers Linux de WSL est nettement plus rapide que sur un lecteur Windows.
- **OpenOrbis** : emplacement attendu par défaut : `/opt/pacbrew/ps4/openorbis`. Remplacer avec `OPENORBIS` si nécessaire.
- **Outils** : Clang/LLD/LLVM 21, CMake, Ninja, `glslangValidator` et Python 3. Mesa requiert aussi Meson, Mako et PyYAML.
- **Console** : PS4 compatible homebrew avec serveur FTP. Port par défaut : 2121 ; réglage par `PS4_FTP_PORT`.

## 🚀 Préparer et construire

Depuis la racine du dépôt :

```bash
bash scripts/seed-build-tree.sh
bash gpu/build-mesa.sh
KIT_TEST_VERSION=00.01 bash samples/kit-test/build.sh
```

Le script de préparation crée par défaut `~/ps4kit-build` et le lien `~/ps4-kit`. Il copie un sysroot existant ; `SEED_SYSROOT` permet de préciser sa source. Pour reconstruire le sysroot, consulter `toolchain/prepare-sysroot.sh` et `toolchain/build-libcxx.sh`.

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

## 🧰 Sélection de LLVM pour Kodi

> Version : 1.0 | Dernière mise à jour : 2026-12-14 23:27 (Europe/Paris)

LLVM 21 reste le choix par défaut. Pour Kodi, sélectionner LLVM 22 déjà installé avec `CLANG_VER=22` avant de charger `env.sh` ou de configurer CMake. En invocation directe, `-DCLANG_VER=22` est également possible. Si les deux sélections sont présentes, elles doivent coïncider.

Un changement de compilateur exige un nouveau répertoire de build et un sysroot dont l'ABI est cohérente. Ce réglage ne choisit pas à lui seul libc++, libc++abi ou libunwind : leur construction et le contrat `wchar_t` de Kodi restent à qualifier dans l'issue #1. Ne pas réutiliser un ancien sysroot sans vérifier ce contrat.

Validation locale : `python3 -B toolchain/test-compiler-selection.py`, avec CMake, Ninja, Clang/Clang++/llvm-readelf 22. Les fixtures compilent des objets C et C++ Orbis et vérifient les erreurs de sélection ; elles ne contiennent ni runtime complet, ni liaison d'application, ni test console.

## 🧰 Runtime LLVM 22 — candidat Kodi

> Version : 1.0 | Dernière mise à jour : 2026-12-14 23:46 (Europe/Paris)

Le profil candidat Kodi utilise LLVM 22.1.2, libc++/libc++abi/libunwind 22.1.2, les en-têtes OpenOrbis 0.5.4 et des caractères larges de 16 bits. Il est séparé du profil historique LLVM 21. Versions, URL de référence et empreintes des archives : `toolchain/kodi-runtime.lock`. LLVM conserve Apache-2.0 WITH LLVM-exception ; les en-têtes OpenOrbis conservent leurs notices. Ce diagnostic ne redistribue aucune bibliothèque tierce.

Depuis la racine du kit, avec les archives identifiées par le verrou et un répertoire de sortie inexistant :

```bash
python3 -B toolchain/test-kodi-runtime.py
python3 -B toolchain/prepare-kodi-runtime.py prepare \
  --llvm-archive /chemin/llvm-project-22.1.2.src.tar.xz \
  --openorbis-archive /chemin/openorbis-0.5.4.tar.gz \
  --output /chemin/kit-kodi-runtime
bash toolchain/build-kodi-runtime.sh /chemin/kit-kodi-runtime
python3 -B toolchain/qualify-kodi-runtime.py \
  --workspace /chemin/kit-kodi-runtime \
  --kodi /chemin/Kodi-PS4 \
  --output /chemin/kit-kodi-runtime/qualification
```

La préparation vérifie les empreintes, extrait les sources nécessaires et uniquement les en-têtes OpenOrbis, applique les adaptations de plateforme et enregistre l'identité des arbres. Le build vérifie cette identité, reconstruit les trois bibliothèques et les installe dans son sysroot isolé.