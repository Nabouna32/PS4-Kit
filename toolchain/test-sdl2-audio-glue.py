#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compiler le fragment du pilote SDL2 avec des doubles hôte bornés."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--cc", required=True)
args = parser.parse_args()
with tempfile.TemporaryDirectory(prefix="sdl2-audio-glue-") as directory:
    work = Path(directory)
    base = work/"audio/orbis"
    base.mkdir(parents=True)
    (work/"orbis").mkdir()
    for path in ("audio/orbis/SDL_audio.h", "audio/orbis/SDL_error.h",
                 "audio/orbis/SDL_log.h", "audio/orbis/SDL_mutex.h",
                 "audio/SDL_audio_c.h", "audio/SDL_sysaudio.h",
                 "audio/orbis/SDL_orbisaudio.h", "orbis/AudioOut.h",
                 "orbis/UserService.h"):
        (work/path).write_text("/* Types et fonctions fournis par le double C. */\n")
    output = work/"fixture"
    subprocess.run([args.cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-I"+str(base), "-I"+str(work), "-I"+str(ROOT/"runtime"),
                    "-I"+str(ROOT/"toolchain"), str(ROOT/"toolchain/test-sdl2-audio-glue.c"),
                    "-o", str(output)], check=True)
    subprocess.run([str(output)], check=True, timeout=10)
print("PASS SDL2 audio glue, erreurs et cycle de possession avec doubles hôte")
