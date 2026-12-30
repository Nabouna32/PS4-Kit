#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier SDL2 moderne et le vrai renderer Kit, sans exécuter le témoin."""
import argparse
import runpy
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def qualify(sdk, work, mode, original):
    sdk, work = sdk.absolute(), work.absolute()
    if sdk.resolve() != sdk or work.resolve() != work:
        raise ValueError("Répertoires SDK/workspace non canoniques")
    prepared = work/"source"
    preparation = runpy.run_path(str(ROOT/"toolchain/prepare-sdl2.py"))
    expected = preparation["prepared_files"](original.absolute())
    installer = runpy.run_path(str(ROOT/"toolchain/install-port.py"))
    if not installer["check_destination"](expected, prepared):
        raise ValueError("Source préparée absente")
    archive = work/mode/"libSDL2.a"
    if not archive.is_file() or archive.resolve() != archive:
        raise ValueError("Archive SDL2 moderne absente")
    with tempfile.TemporaryDirectory(prefix="link-test-", dir=work) as temporary:
        path = Path(temporary)
        (path/"probe.c").write_text("""#define SDL_MAIN_HANDLED
#include <SDL.h>
int main(void)
{
    SDL_version v;
    SDL_GetVersion(&v);
    if (v.major != 2 || v.minor != 32 || v.patch != 10)
        return 1;
    if (SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0)
        return 2;
    SDL_Quit();
    return 0;
}
""")
        (path/"CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.24)
project(sdl_probe C CXX)
find_package(PS4Kit CONFIG REQUIRED)
add_executable(probe probe.c)
target_include_directories(probe PRIVATE "${SDL_SOURCE}/include")
target_compile_definitions(probe PRIVATE SDL_ORBIS_ENABLE_AUDIO=1 SDL_ORBIS_ENABLE_JOYSTICK=1 SDL_ORBIS_ENABLE_VIDEO=1)
target_link_libraries(probe PRIVATE "${SDL_ARCHIVE}" PS4Kit::Graphics -lSceAudioOut -lScePad -lSceUserService)
set_target_properties(probe PROPERTIES LINKER_LANGUAGE CXX)
target_link_options(probe PRIVATE -Wl,-t)
""")
        subprocess.run(["cmake", "-S", str(path), "-B", str(path/"build"), "-G", "Ninja",
                        "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                        "-DCMAKE_BUILD_TYPE="+mode.capitalize(),
                        "-DSDL_SOURCE="+str(prepared), "-DSDL_ARCHIVE="+str(archive)],
                       check=True, stdout=subprocess.DEVNULL)
        result = subprocess.run(["cmake", "--build", str(path/"build"), "--parallel", "2"],
                                check=False, text=True, capture_output=True)
        if result.returncode:
            raise ValueError(result.stdout[-16000:] + result.stderr[-16000:])
        for member in ("SDL_orbisaudio.c.obj", "SDL_sysjoystick.c.obj", "SDL_orbisvideo.c.obj"):
            if f"{archive}({member})" not in result.stdout:
                raise ValueError("Pilote SDL2 moderne absent de la liaison : " + member)
        if str(sdk/"lib/libSDL2.a") in result.stdout:
            raise ValueError("Ancien SDL2 du SDK lié par erreur")
        subprocess.run(["python3", "-B", str(ROOT/"toolchain/check-oelf-dynamic.py"),
                        str(path/"build/probe")], check=True)
        print("PASS liaison SDL2 moderne", mode, "trois pilotes, aucune exécution")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("workspace", type=Path)
    parser.add_argument("mode", choices=("debug", "release"))
    parser.add_argument("original", type=Path)
    args = parser.parse_args()
    try:
        qualify(args.sdk, args.workspace, args.mode, args.original)
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Liaison SDL2 refusée : {error}\n")
