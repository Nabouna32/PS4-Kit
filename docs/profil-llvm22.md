# Compiler une application avec LLVM 22

> Version : 1.1 | Dernière mise à jour : 2026-12-19 19:58 (Europe/Paris)

[Kit commun](integration.md) · [Produire un export](sdk-llvm22.md)

Un export contient les bibliothèques et en-têtes cibles. Installer sur Linux ou WSL
Clang, LLD et les outils LLVM 22, Python 3.11+, CMake 3.24+, Ninja et pkg-config.

## Premier exécutable

Depuis la racine du kit, indiquer le chemin absolu de l’export.

```bash
SDK=/chemin/export
./ps4-kit verify --output "$SDK"
cmake -G Ninja -S samples/hello-llvm22 -B build/hello \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build build/hello
llvm-readelf-22 -h build/hello/hello
```

| Besoin | Intégration |
|---|---|
| C et C++ | Reprendre le [CMakeLists.txt](../samples/hello-llvm22/CMakeLists.txt) et remplacer les sources |
| EGL et GLES | Lier la cible `PS4Kit::Graphics` et inclure `<ps4-kit/window.h>` pour le contrat de fenêtre native |
| Vérifier le kit | `./ps4-kit check "$SDK"` compile aussi la [sonde EGL](../gpu/egl-probe.c) |

Le résultat est un ELF Orbis. Son édition de liens ne vérifie ni le rendu ni le démarrage sur console.
Utiliser un dossier de compilation neuf en changeant de profil. Le profil LLVM 22 emploie
un `wchar_t` de 16 bits et requiert des dépendances compatibles avec cette ABI.
