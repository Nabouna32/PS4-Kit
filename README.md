# ps4-kit

A shared foundation for homebrew PS4 ports: a toolchain, a runtime, a Vulkan driver, a display
presenter and packaging scripts, maintained in one place instead of as a separate copy inside every
port.

ps4-kit builds on the open-source [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
toolchain. It uses no official Sony SDK.

## Features

- **Toolchain:** clang 21 and libc++ 21 on top of the OpenOrbis C runtime (musl), tuned for the PS4's
  CPU (AMD Jaguar, `-march=btver2`). Includes a CMake toolchain file and a libc header overlay.
- **Runtime:**
  - a dlmalloc heap with blocking locks, per-thread arenas and overflow heaps;
  - thread-safe stdio;
  - a file layer: `*at` calls, a working directory, path cleanup;
  - DNS, plus SMB and NFS shares under `/net`;
  - lazily backed thread stacks;
  - thread priorities by name, and round-robin scheduling;
  - a starvation guard.
- **Diagnostics:**
  - a crash log;
  - a sampling profiler and a hot-function profiler;
  - thread dumps;
  - the kernel's view of every thread (running, ready, or what it sleeps on).

  Every diagnostic can be switched off.
- **Vulkan:** Mesa 26.0.8 with RADV on the PS4's GPU (GCN 1.1, Liverpool), carried as a series of
  35 PS4 patches, plus a Vulkan swapchain on VideoOut.
- **Direct3D:**
  - Direct3D 12 through vkd3d, with a DXGI swap chain on VideoOut.
  - `D3DCompile`, backed by bytecode from Microsoft's compiler.
  - An experimental Direct3D 9 subset.
- **Packaging:** builds `eboot.bin` and a `.pkg`, and uploads to a console over FTP.

## Status

Newer ports (Conker: Live & Reloaded, Tekken Tag 2, Etterna, Godot, Space Cadet Pinball) build on
ps4-kit. It merges the separate copies that had grown inside twelve earlier ports (CEMUPS4, Conker,
March33, Resonance, SMW, SSBU, Sonic, Vita3K/HENkaku, rcps3, xemu-ps4, G-Diffuser, PS2/DawnStation),
keeping each copy's fixes. Those ports still carry their own copies. `docs/merge-notes/` records
where each piece came from, and what each port needs to set when it moves over.

## Repository layout

| Path | Contents |
|---|---|
| `ps4-kit.cmake` | CMake entry points: `ps4_kit_app`, `ps4_kit_link_mesa`, `ps4_kit_link_vkd3d`, `ps4_kit_link_d3d9` |
| `toolchain/` | Toolchain file, `env.sh`, libc header overlay, sysroot and libc++ build scripts |
| `runtime/` | Runtime sources. Public API: `ps4_kit.h`, `ps4_kit_diag.h`, `ps4_kit_io.h` |
| `gpu/` | `build-mesa.sh` and `mesa-patches/`; Vulkan WSI (`ps4_vk_wsi.*`); Direct3D 12 (`build-vkd3d.sh`, `ps4_d3d12.*`); `ps4_d3dcompile.c`; Direct3D 9 (`ps4_d3d9.*`, `d3d9-shaders/`) |
| `scripts/` | Build-tree setup, packaging, upload, crash-log and profile tools, `d3dcompile-helper.py` |
| `samples/kit-test/` | Self-test and benchmarks that run on the console; also the template for a new port |
| `samples/d3d9-test/` | Sample client for the Direct3D 9 layer |
| `docs/` | Platform notes and per-port findings |

## Requirements

- **Build host:** Linux or WSL 2. Building inside WSL's own file system is much faster than building
  on a Windows drive.
- **Toolchain:**
  - OpenOrbis from PacBrew, at `/opt/pacbrew/ps4/openorbis` (override with `OPENORBIS`);
  - clang, lld and llvm 21;
  - CMake, Ninja and `glslangValidator`;
  - Python 3.
- **Console:** a PS4 that runs homebrew and has an FTP server (port 2121 by default; override with
  `PS4_FTP_PORT`).

## Getting started

Set up the build tree once, build the Mesa driver, then build the sample:

```bash
bash ~/ps4-kit/scripts/seed-build-tree.sh      # once: creates ~/ps4kit-build, the ~/ps4-kit link and the sysroot
bash ~/ps4-kit/gpu/build-mesa.sh               # RADV static libraries in ~/ps4kit-build/build/mesa
KIT_TEST_VERSION=00.01 bash ~/ps4-kit/samples/kit-test/build.sh
```

How `seed-build-tree.sh` gets the sysroot:
- **Default:** it copies the sysroot from an existing tree; `SEED_SYSROOT` names which one.
- **Building it from source:** run `toolchain/prepare-sysroot.sh` and `toolchain/build-libcxx.sh`.

Upload the package to the console:

```bash
scripts/upload.sh out/PS4Kit-Test-v00.01.pkg <console-ip>
```

On Windows, run `upload.sh` from Git Bash rather than from WSL: the console has been seen to undo
uploads sent from inside WSL.

## Using ps4-kit in a port

```cmake
include(~/ps4-kit/ps4-kit.cmake)

add_executable(app ...)
ps4_kit_link_mesa(app)   # if the app renders with Vulkan
ps4_kit_app(app)         # runtime objects, linker wraps, eboot.bin
```

Configure with `-DCMAKE_TOOLCHAIN_FILE=~/ps4-kit/toolchain/ps4-kit-toolchain.cmake`, or use the
`ps4_cmake` helper from `toolchain/env.sh`.

Heap and diagnostics settings are documented in the runtime headers. Profilers start disabled.

### 🔧 Sélection de LLVM pour Kodi

> Version : 1.0 | Dernière mise à jour : 2026-12-14 23:27 (Europe/Paris)

LLVM 21 reste le choix par défaut du kit. Pour la migration Kodi, les scripts et
CMake peuvent sélectionner LLVM 22 déjà installé, en exportant CLANG_VER=22
avant de charger env.sh ou de configurer CMake. En invocation directe, une
option CMake -DCLANG_VER=22 est également possible. Si les deux sélections
sont présentes, elles doivent coïncider.

Un changement de compilateur exige un nouveau répertoire de build et un
sysroot dont l'ABI est cohérente. Ce réglage ne choisit pas à lui seul la
version de libc++, libc++abi ou libunwind : leur construction et le contrat
wchar_t de Kodi restent à qualifier dans #1. Ne pas réutiliser un sysroot
ancien sans vérifier ce contrat.

Validation locale : python3 -B toolchain/test-compiler-selection.py, avec
CMake, Ninja, clang/clang++/llvm-readelf 22. Les fixtures compilent des objets
C et C++ Orbis et vérifient les erreurs de sélection ; elles ne contiennent
ni runtime complet ni liaison d'application ni test console.

### 🧰 Runtime LLVM 22 — candidat Kodi

> Version : 1.0 | Dernière mise à jour : 2026-12-14 23:46 (Europe/Paris)

Le profil candidat Kodi utilise LLVM 22.1.2, libc++/libc++abi/libunwind
22.1.2, les headers OpenOrbis 0.5.4 et des caractères larges de 16 bits.
Il est séparé du profil historique LLVM 21. Les versions, les URL de
référence et empreintes des archives sont dans toolchain/kodi-runtime.lock.
Le code LLVM conserve Apache-2.0 WITH LLVM-exception ; ses textes de
licence sont extraits avec les sources. Les headers OpenOrbis conservent
leurs notices. Ce diagnostic ne redistribue aucune bibliothèque tierce.

Depuis la racine du kit, avec les archives locales identifiées par le verrou
et un répertoire de sortie inexistant :

~~~bash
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
~~~

La préparation vérifie les empreintes, extrait les sources nécessaires et
uniquement les headers OpenOrbis, applique les adaptations de plateforme
et enregistre l'identité des arbres. Le build vérifie cette identité,
reconstruit les trois bibliothèques et les installe dans son sysroot isolé.
Un changement des sources ou du verrou exige un nouveau workspace. Aucun
binôme hôte/cible ni archive du SDK v1 n'est réutilisé.

La qualification compile les sources de sondes ABI de Kodi et le cœur du
kit, compare les 24 champs C/C++ au témoin et contrôle les symboles TLS.
Deux reconstructions indépendantes ont produit les trois archives à l'identique ; les résultats et les imports sont dans [la preuve JSON](docs/evidence/kodi-runtime-llvm22.json).
Elle réalise seulement un lien relogeable : les imports système restants
sont inventoriés, pas masqués. Ce n'est pas un SDK complet, un exécutable,
un paquet ni un essai PS4. Le profil de consommation, les services C et
la pile EGL/GLES restent à qualifier dans #1 et Nabouna32/Kodi-PS4#274.

### 🔗 Qualification du lien C pour Kodi

> Version : 1.0 | Dernière mise à jour : 2026-12-14 23:59 (Europe/Paris)

Le candidat Kodi utilise le profil CMake PS4_KIT_STANDARD_EXEC_MMAP=ON :
les allocations de mémoire exécutable suivent les appels POSIX ordinaires
et leurs erreurs, sans sondes ni mécanismes spécifiques aux émulateurs.
Les API propres à ces mécanismes sont absentes du profil. Le comportement
historique des autres consommateurs n'est pas modifié. La compatibilité des
dépendances et extensions Kodi doit encore être vérifiée.

Après la construction du candidat LLVM 22 ci-dessus, avec l'archive
OpenOrbis 0.5.4 d'empreinte verrouillée et les sources de Kodi :

~~~bash
python3 -B toolchain/test-kodi-link.py
python3 -B toolchain/qualify-kodi-link.py \
  --workspace /chemin/kit-kodi-runtime \
  --kodi /chemin/Kodi-PS4 \
  --openorbis-archive /chemin/openorbis-0.5.4.tar.gz \
  --output /chemin/kit-kodi-runtime/qualification-elf
~~~

Le diagnostic extrait uniquement les bibliothèques C et interfaces nécessaires
au lien, sans reprendre les anciennes archives C++. Il compile le cœur du
kit, le gestionnaire mémoire et le registre TLS, ainsi que les sondes ABI de
Kodi. Les trois fonctions de chaînes larges de la libc sont testées sur hôte
en tant que routines pures, sans appels système. Les deux liens ELF sont
contrôlés sans symbole fort non résolu, avec les noms de dépendances attendus,
les imports attribués aux interfaces et le segment TLS inspecté.

Il s'agit d'une preuve de lien sur le sous-ensemble décrit, et non de la
qualification d'un chargeur, de l'ensemble des modules du kit, de Kodi, d'un
paquet ou d'une exécution sur console. Les archives C de cette expérience
sont des entrées OpenOrbis vérifiées, pas une reconstruction source de la libc.
Deux liens indépendants ont produit les mêmes ELF, avec 88 imports chacun attribués aux interfaces attendues. Voir [la preuve JSON](docs/evidence/kodi-runtime-link.json).
Le [profil graphique Mesa/EGL/GLES hors écran](docs/kodi-mesa-offscreen.md) compile et se lie avec ce runtime. Le [presenter VideoOut candidat](docs/kodi-videoout.md) est qualifié sur pilote simulé et lié pour Orbis ; son [raccordement EGL natif à Mesa](docs/kodi-mesa-native.md) compile et se lie ; le [profil SDK exportable et consommable par CMake](docs/kodi-sdk.md) est qualifié sur les sondes Kodi. La configuration/compilation de Kodi lui-même et la présentation réelle restent dans #1.

### 🧪 Destructeurs TLS

Le registre pthread du runtime est isolé dans runtime/ps4_thread_dtors.c.
Une erreur d'initialisation, d'allocation ou d'enregistrement remonte à
libc++abi ; une entrée non enregistrée est libérée. Les destructeurs
enregistrés sont exécutés en ordre inverse sur le thread qui les possède.

Vérification hôte : python3 -B toolchain/test-thread-dtors.py (Clang 22).
Les paramètres --openorbis et --overlay permettent également de compiler
le même registre en objet Orbis avec un sysroot de diagnostic identifié.
La qualification du lien libc++abi et de l'arrêt réel reste à effectuer.
Le registre ne gère pas la durée de vie de DSO déchargés ni ne garantit
l'ordre d'arrêt de tous les services d'une application.

## Platform notes

These pitfalls of the PS4 toolchain and system shaped the kit's design. Keep them in mind when
changing it or porting onto it.

- **Undefined weak symbols break the eboot.** A weak symbol that nothing defines becomes an import,
  and `create-fself` rejects the eboot with "missing module for symbol". Hooks therefore get weak
  no-op definitions, not weak declarations.
- **`--wrap` leaves imports behind.**
  - The wrapped name stays an import. So functions that no linked system library exports
    (`mkdirat`, `renameat`, `faccessat`, `readlinkat`) are defined outright instead of wrapped.
  - If nothing in the program calls a wrapped function, `__real_<name>` also stays an import. So
    wraps of libc functions are linked with `--undefined=<name>`, which pulls in the libc member.
- **Include order:** libc++'s include flags must come before the libc overlay's.
- **stdio is not thread-safe by default.**
  - musl enables its per-`FILE` locks only in its own `pthread_create`, and PS4 threads come from
    libkernel, so those locks never turn on.
  - Unbuffered streams such as stderr write through a buffer on the printing thread's stack, so
    concurrent prints corrupt each other's stacks.
  - `runtime/ps4_stdio.cpp` wraps every stdio output call in one recursive lock. Ports must keep
    these wraps, and must not print through `*_unlocked` calls from several threads.
  - The `snprintf` family writes to a stack-local `FILE` and does not take the lock.
- **Scheduling is strictly by priority.**
  - Priorities run from 256 (highest) to 767 (lowest); the default is 700.
  - Threads of the same priority get no time slices: a busy thread keeps its core until it blocks.
  - A starved thread is never boosted. Busy-wait loops written for Windows can therefore occupy
    every core while the thread they wait on is ready but never runs.
  - `ps4_kit_start_starvation_guard` reads the kernel's thread state each period, and raises the
    priority of any thread left ready without a core for too long.
  - `ps4_kstate_report` writes that state into a freeze report without using signals, stdio or the
    heap.

## License

ps4-kit is released under the MIT License; see [`LICENSE`](LICENSE). The Mesa patches are covered by
Mesa's MIT license, and `runtime/third_party/dlmalloc` keeps Doug Lea's notice.

This project is not affiliated with or endorsed by Sony Interactive Entertainment. "PlayStation" and
"PS4" are trademarks of Sony Interactive Entertainment Inc.
