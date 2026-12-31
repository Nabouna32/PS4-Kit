#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Construire et qualifier un fournisseur SDL2 Orbis D/R sans modifier le SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PREPARE = runpy.run_path(str(ROOT/"toolchain/prepare-sdl2.py"))
NOTICES = runpy.run_path(str(ROOT/"toolchain/sdl2-notices.py"))
INSTALL = runpy.run_path(str(ROOT/"toolchain/install-port.py"))
VERSION = "2.32.10"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def metadata(mode):
    if mode not in ("debug", "release"):
        raise ValueError("Profil SDL2 inconnu")
    config = '''# SDL2 Orbis, fournisseur statique PS4 Kit
if(NOT DEFINED PS4_KIT_ROOT OR NOT IS_DIRECTORY "${PS4_KIT_ROOT}")
  message(FATAL_ERROR "SDL2 Orbis nécessite le toolchain PS4 Kit")
endif()
if(NOT CMAKE_BUILD_TYPE STREQUAL "@PROFILE@")
  message(FATAL_ERROR "Profil SDL2 attendu : @PROFILE@")
endif()
get_filename_component(_sdl2_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." REALPATH)
set(_sdl2_archive "${_sdl2_prefix}/lib/libSDL2.a")
if(NOT EXISTS "${_sdl2_archive}")
  message(FATAL_ERROR "Archive SDL2 Orbis absente")
endif()
if(TARGET SDL2::SDL2-static)
  get_target_property(_existing SDL2::SDL2-static IMPORTED_LOCATION)
  if(NOT _existing STREQUAL _sdl2_archive)
    message(FATAL_ERROR "Un autre fournisseur SDL2 est déjà sélectionné")
  endif()
  return()
endif()
if(TARGET SDL2::SDL2)
  message(FATAL_ERROR "Un autre fournisseur SDL2 est déjà sélectionné")
endif()
find_package(PS4Kit CONFIG REQUIRED
  PATHS "${PS4_KIT_ROOT}/lib/cmake/PS4Kit" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
get_target_property(_graphics_root PS4Kit::Graphics INTERFACE_INCLUDE_DIRECTORIES)
if(NOT _graphics_root STREQUAL "${PS4_KIT_ROOT}/include")
  message(FATAL_ERROR "Le fournisseur graphique n'appartient pas au SDK sélectionné")
endif()
add_library(SDL2::SDL2-static STATIC IMPORTED)
set_target_properties(SDL2::SDL2-static PROPERTIES
  IMPORTED_LOCATION "${_sdl2_archive}"
  INTERFACE_INCLUDE_DIRECTORIES "${_sdl2_prefix}/include;${_sdl2_prefix}/include/SDL2"
  INTERFACE_COMPILE_DEFINITIONS "SDL_ORBIS_ENABLE_AUDIO=1;SDL_ORBIS_ENABLE_JOYSTICK=1;SDL_ORBIS_ENABLE_VIDEO=1"
  INTERFACE_LINK_LIBRARIES "PS4Kit::Graphics;-lSceAudioOut;-lScePad;-lSceUserService")
add_library(SDL2::SDL2 ALIAS SDL2::SDL2-static)
set(SDL2_VERSION "2.32.10")
set(SDL2_FOUND TRUE)
'''.replace("@PROFILE@", mode.capitalize())
    version = '''set(PACKAGE_VERSION "2.32.10")
if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)
  set(PACKAGE_VERSION_EXACT TRUE)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
elseif(PACKAGE_FIND_VERSION_MAJOR EQUAL 2 AND PACKAGE_FIND_VERSION VERSION_LESS PACKAGE_VERSION)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
else()
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
endif()
'''
    # The absolute (relocatable) archive is intentional: the Kit still
    # supplies an old -lSDL2 and its -L can precede this package's path.
    pc = '''prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include

Name: sdl2
Description: SDL2 statique pour Orbis, PS4 Kit
Version: 2.32.10
Requires.private: ps4kit-graphics
Libs: ${libdir}/libSDL2.a
Libs.private: -lSceAudioOut -lScePad -lSceUserService
Cflags: -I${includedir} -I${includedir}/SDL2 -DSDL_ORBIS_ENABLE_AUDIO=1 -DSDL_ORBIS_ENABLE_JOYSTICK=1 -DSDL_ORBIS_ENABLE_VIDEO=1
'''
    return {"lib/cmake/SDL2/SDL2Config.cmake": config.encode(),
            "lib/cmake/SDL2/SDL2ConfigVersion.cmake": version.encode(),
            "lib/pkgconfig/sdl2.pc": pc.encode()}


def package_files(mode, source, archive, notices, build_identity, attestations=None):
    if not archive.startswith(b"!<arch>\n"):
        raise ValueError("Archive SDL2 invalide")
    files = metadata(mode)
    for path in sorted((source/"include").glob("*.h")):
        if path.resolve() != path or not path.is_file():
            raise ValueError("En-tête SDL2 redirigé")
        files["include/SDL2/"+path.name] = path.read_bytes()
    if "include/SDL2/SDL_config_orbis.h" not in files or "include/SDL2/SDL_version.h" not in files:
        raise ValueError("En-têtes SDL2 incomplets")
    files["lib/libSDL2.a"] = archive
    files.update({"share/licenses/sdl2/"+name: data for name, data in notices.items()})
    if attestations:
        files.update({"share/"+name: data for name,data in attestations.items()})
    files["share/sdl2-build.json"] = (json.dumps(dict(build_identity, profile=mode,
                                               archive_sha256=digest(archive)),
                                               sort_keys=True, indent=2)+"\n").encode()
    files["share/sdl2-artifacts.sha256"] = "".join(
        digest(data)+"  "+name+"\n" for name,data in sorted(files.items())).encode()
    return {Path(name): data for name,data in files.items()}


PROBE = r"""#include <SDL2/SDL.h>
#if SDL_MAJOR_VERSION != 2 || SDL_MINOR_VERSION != 32 || SDL_PATCHLEVEL != 10
#error wrong SDL header
#endif
#if SDL_ORBIS_ENABLE_AUDIO != 1 || SDL_ORBIS_ENABLE_VIDEO != 1 || SDL_ORBIS_ENABLE_JOYSTICK != 1
#error wrong SDL driver configuration
#endif
int main(void)
{
    SDL_version version;
    SDL_GetVersion(&version);
    if (version.major != 2 || version.minor != 32 || version.patch != 10)
        return 1;
    if (SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0)
        return 2;
    SDL_Quit();
    return 0;
}
"""


def verify_trace(result, archive, sdk):
    if result.returncode:
        raise ValueError(result.stdout[-20000:]+result.stderr[-20000:])
    for member in ("SDL_orbisaudio.c.obj", "SDL_sysjoystick.c.obj", "SDL_orbisvideo.c.obj"):
        if f"{archive}({member})" not in result.stdout:
            raise ValueError("Pilote SDL2 moderne absent de la liaison : "+member)
    if str(sdk/"lib/libSDL2.a") in result.stdout:
        raise ValueError("Ancien SDL2 du SDK lié")


def pc_flags(prefix, sdk):
    env = dict(os.environ, PKG_CONFIG_LIBDIR=f"{prefix}/lib/pkgconfig:{sdk}/lib/pkgconfig")
    env.pop("PKG_CONFIG_PATH", None)
    env.pop("PKG_CONFIG_SYSROOT_DIR", None)
    version = subprocess.check_output(["pkg-config","--modversion","sdl2"],env=env,text=True).strip()
    if version != VERSION:
        raise ValueError("Version pkg-config SDL2 incorrecte")
    def flags(option):
        values = shlex.split(subprocess.check_output(["pkg-config","--static",option,"sdl2"],env=env,text=True))
        return [v[:2]+str(Path(v[2:]).resolve()) if v.startswith(("-I","-L")) else
                str(Path(v).resolve()) if v.startswith("/") else v for v in values]
    cflags, libs = flags("--cflags"), flags("--libs")
    if (str(prefix/"lib/libSDL2.a") not in libs or "-lSDL2" in libs or
        not {"-lSceAudioOut","-lScePad","-lSceUserService","-lEGL","-lvulkan_radeon"} <= set(libs)):
        raise ValueError("Fermeture pkg-config SDL2 incomplète ou ambiguë")
    return cflags, libs


def verify_consumer(prefix, sdk, mode, parent):
    archive = prefix/"lib/libSDL2.a"
    cflags, libs = pc_flags(prefix,sdk)
    with tempfile.TemporaryDirectory(prefix="sdl2-consumer-",dir=parent) as temp:
        path=Path(temp)
        for name in ("probe.c","probe.cpp"):
            (path/name).write_text(PROBE)
        (path/"CMakeLists.txt").write_text('''cmake_minimum_required(VERSION 3.24)
project(sdl2_provider_test C CXX)
find_package(SDL2 2.32.10 EXACT CONFIG REQUIRED
  PATHS "${SDL2_PREFIX}/lib/cmake/SDL2" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(c-probe probe.c)
target_link_libraries(c-probe PRIVATE SDL2::SDL2-static)
add_executable(cxx-probe probe.cpp)
target_link_libraries(cxx-probe PRIVATE SDL2::SDL2)
add_executable(pc-probe probe.c)
target_compile_options(pc-probe PRIVATE ${SDL2_PC_CFLAGS})
target_link_libraries(pc-probe PRIVATE ${SDL2_PC_LIBS})
foreach(name c-probe cxx-probe pc-probe)
  target_link_options(${name} PRIVATE -Wl,-t)
endforeach()
''')
        subprocess.run(["cmake","-S",str(path),"-B",str(path/"build"),"-G","Ninja",
                        "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                        "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DSDL2_PREFIX="+str(prefix),
                        "-DSDL2_PC_CFLAGS="+";".join(cflags),"-DSDL2_PC_LIBS="+";".join(libs)],
                       check=True,stdout=subprocess.DEVNULL)
        for name in ("c-probe","cxx-probe","pc-probe"):
            result=subprocess.run(["cmake","--build",str(path/"build"),"--target",name,"--parallel","2"],
                                  capture_output=True,text=True)
            verify_trace(result,archive,sdk)
            subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(path/"build"/name)],check=True)
    print("PASS",mode,"C/C++ CMake et pkg-config (trois liens Orbis)",flush=True)


def qualify(sdk, original, work):
    sdk,original,work=(p.absolute() for p in (sdk,original,work))
    if (any(p.resolve()!=p or not p.is_dir() for p in (sdk,original,work))
        or work.is_relative_to(sdk) or any((p/"sdk-manifest.json").exists() for p in (work,*work.parents))):
        raise ValueError("Workspace canonique hors SDK requis")
    sdk_manifest=sdk/"sdk-manifest.json"
    if not sdk_manifest.is_file() or sdk_manifest.resolve()!=sdk_manifest:
        raise ValueError("Manifeste SDK absent")
    guard=runpy.run_path(str(ROOT/"scripts/disk_guard.py"))
    guard["admit_build"](work,1_000_000_000)
    prepared=work/"source"
    print(PREPARE["prepare"](original,prepared),flush=True)
    receipt=(prepared/PREPARE["RECEIPT"]).read_bytes()
    source_lock=(ROOT/"toolchain/sdl2-orbis-source.lock.json").read_bytes()
    source_record=json.loads(source_lock)
    attestations={"sdl2.lock.json":source_lock, "sdl2-prepared.json":receipt,
                  "sdk-manifest.sha256":(digest(sdk_manifest.read_bytes())+"\n").encode()}
    identity={"version":VERSION,
              "source_commit":source_record["commit"],
              "upstream_commit":source_record["upstream_commit"],
              "source_lock_sha256":digest(source_lock),
              "source_inventory_sha256":json.loads(receipt)["source_inventory_sha256"],
              "prepared_receipt_sha256":digest(receipt),
              "sdk_manifest_sha256":digest(sdk_manifest.read_bytes()),
              "drivers":["audio","joystick","video"]}
    notices=NOTICES["assemble"](original)
    all_files={}
    for mode in ("debug","release"):
        build=work/mode
        subprocess.run(["cmake","-S",str(prepared/"orbis"),"-B",str(build),"-G","Ninja",
                        "-DPS4=ON","-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                        "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DORBIS_MESA_SRC="+str(sdk),
                        "-DSDL_ORBIS_AUDIO=ON","-DSDL_ORBIS_JOYSTICK=ON","-DSDL_ORBIS_VIDEO=ON"],
                       check=True)
        subprocess.run(["cmake","--build",str(build),"--target","SDL2-static","--parallel","4"],check=True)
        archive=build/"libSDL2.a"
        data=archive.read_bytes()
        # Do not publish host paths embedded by __FILE__ or debug metadata.
        locations = {work, sdk, original, ROOT}
        home = Path.home().resolve()
        if any(path.is_relative_to(home) for path in locations):
            locations.add(home)
        for path in locations:
            if str(path).encode() in data:
                raise ValueError("L'archive SDL2 contient encore un chemin local")
        all_files.update({Path(mode)/name: data for name,data in
                          package_files(mode,prepared,data,notices,identity,attestations).items()})
    candidate=work/"candidate"

    def verify_package(root):
        for mode in ("debug","release"):
            prefix=root/mode
            subprocess.run(["sha256sum","-c","share/sdl2-artifacts.sha256"],cwd=prefix,
                           check=True,stdout=subprocess.DEVNULL)
            verify_consumer(prefix,sdk,mode,work)
            manifest=prefix/"share/sdl2-artifacts.sha256"
            print(mode,"manifest",digest(manifest.read_bytes()),flush=True)

    if candidate.exists() or candidate.is_symlink():
        # Existing candidate must be byte-exact. No implicit replacement.
        print(INSTALL["install"](all_files,candidate),flush=True)
        verify_package(candidate)
    else:
        # Never publish an unqualified candidate after a failed link.
        with tempfile.TemporaryDirectory(prefix="sdl2-package-",dir=work) as temp:
            staged=Path(temp)/"candidate"
            print(INSTALL["install"](all_files,staged),flush=True)
            verify_package(staged)
            if candidate.exists() or candidate.is_symlink():
                raise ValueError("Candidat apparu pendant la qualification")
            staged.rename(candidate)
    print("Candidat SDL2 D/R qualifié en liaison, SDK non modifié :",candidate,flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("original",type=Path)
    parser.add_argument("workspace",type=Path)
    args=parser.parse_args()
    try:
        qualify(args.sdk,args.original,args.workspace)
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"SDL2 fournisseur refusé : {error}\n")
