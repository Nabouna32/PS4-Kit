#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exécuter le véritable fragment SDL2 Pad avec des doubles hôte bornés."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--cc", required=True)
args = parser.parse_args()
with tempfile.TemporaryDirectory(prefix="sdl2-pad-glue-") as directory:
    work = Path(directory)
    base = work/"joystick/orbis"
    base.mkdir(parents=True)
    (work/"orbis").mkdir()
    for path in ("joystick/orbis/SDL_error.h", "joystick/orbis/SDL_events.h",
                 "joystick/orbis/SDL_joystick.h", "joystick/orbis/SDL_log.h", "joystick/orbis/SDL_timer.h",
                 "joystick/SDL_sysjoystick.h", "joystick/SDL_joystick_c.h",
                 "joystick/usb_ids.h", "orbis/Pad.h", "orbis/UserService.h"):
        (work/path).write_text("/* Types et fonctions fournis par le double C. */\n")
    output = work/"fixture"
    subprocess.run([args.cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unused-parameter",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-I"+str(base), "-I"+str(work), "-I"+str(ROOT/"runtime"),
                    "-I"+str(ROOT/"toolchain"), str(ROOT/"toolchain/test-sdl2-pad-glue.c"),
                    "-o", str(output)], check=True)
    subprocess.run([str(output)], check=True, timeout=10)
print("PASS SDL2 pad glue : possession, lectures, axes, vibrations et fermeture")
