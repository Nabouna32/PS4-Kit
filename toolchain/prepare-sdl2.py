#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préparer une unique copie de travail SDL2 Orbis depuis les blobs verrouillés."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
FETCH = runpy.run_path(str(ROOT/"toolchain/fetch-sdl2-source.py"))
NOTICE = "/* Adaptation PS4 Kit : voir toolchain/prepare-sdl2.py et issue #791. */\n"


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError("Ancrage SDL2 absent ou ambigu")
    return text.replace(old, new, 1)


def replace_range(text, first, last, replacement):
    if text.count(first) != 1 or text.count(last) != 1:
        raise ValueError("Section SDL2 absente ou ambiguë")
    start, end = text.index(first), text.index(last)
    if start >= end:
        raise ValueError("Ordre des sections SDL2 différent")
    return text[:start] + replacement + text[end:]


def adapt(name, data):
    text = data.decode("utf-8")
    if name == "include/SDL_config_orbis.h":
        text = replace_once(text, "#define HAVE_PTHREAD_NP_H 1",
                            "/* PS4 Kit ne fournit pas pthread_np.h. */")
    elif name in ("src/audio/orbis/SDL_orbisaudio.c", "src/joystick/orbis/SDL_sysjoystick.c"):
        category = "AUDIO" if "/audio/" in name else "PAD"
        text = replace_once(text, "#include <orbis_log.h>", "/* SDL_Log : aucune dépendance au logger tiers. */")
        text = replace_once(text, f'''    if (orbis_log_enabled()) {{
        orbis_log("SDL_ORBIS_{category}: %s", line);
    }} else {{
        SDL_Log("SDL_ORBIS_{category}: %s", line);
    }}''', f'    SDL_Log("SDL_ORBIS_{category}: %s", line);')
    elif name == "src/video/orbis/SDL_orbisvideo.c":
        text = replace_once(text, "#include <orbis_log.h> /* orbis-compat: routed to netlog/klog once ps4_app_init() registered a sink */",
                            "#include <ps4-kit/window.h>")
        text = replace_once(text, '    orbis_log(ORBIS_LOG_PREFIX "%s", line);\n', "")
        text = replace_range(text, "static void ORBIS_GetScreenSize(int *w, int *h)",
                             "static const char *ORBIS_EGLErrorName", '''static void ORBIS_GetScreenSize(int *w, int *h)
{
    *w = KP_MESA_WIDTH;
    *h = KP_MESA_HEIGHT;
}

''')
        # Exclure les déclarations de structures provenant d'un SDK dont les
        # droits ne sont pas établis. Ne pas simuler de notification de focus.
        text = replace_range(text,
            "/* App lifecycle: PS button / system UI overlay / background execution       */",
            "static int ORBIS_ShowMessageBox(_THIS", '''/* Notifications natives de cycle de vie non qualifiées dans le Kit. */
static void ORBIS_PumpEvents(_THIS)
{
    (void)_this;
    /* Les manettes sont traitées par leur propre sous-système. */
}

/* Aucun dialogue système qualifié : ne pas choisir un bouton à la place de l'utilisateur. */
static int ORBIS_ShowMessageBoxImpl(const SDL_MessageBoxData *messageboxdata, int *buttonid)
{
    (void)messageboxdata;
    (void)buttonid;
    return SDL_SetError("Native message box is not available on Orbis");
}

''')
    else:
        raise ValueError("Source d'adaptation SDL2 inconnue")
    if "orbis_log(" in text or "orbis_log_enabled(" in text or "ORBIS_sceSystemService" in text:
        raise ValueError("Dépendance au SDK tiers encore présente")
    return (NOTICE + text).encode("utf-8")


ADAPTED = {"include/SDL_config_orbis.h", "src/audio/orbis/SDL_orbisaudio.c",
           "src/joystick/orbis/SDL_sysjoystick.c", "src/video/orbis/SDL_orbisvideo.c"}


def prepared_files(source):
    lock = json.loads(FETCH["LOCK"].read_text())
    identity = FETCH["verify"](source, lock)
    files = {Path(name): (source/name).read_bytes() for name in lock["files"]}
    for name in ADAPTED:
        files[Path(name)] = adapt(name, files[Path(name)])
    receipt = {"source_inventory_sha256": identity, "files": {
        path.as_posix(): hashlib.sha256(data).hexdigest() for path,data in sorted(files.items())}}
    files[Path("ps4-kit-sdl2-prepared.json")] = (json.dumps(receipt, sort_keys=True, indent=2)+"\n").encode()
    return files


def prepare(source, output):
    files = prepared_files(source)
    installer = runpy.run_path(str(ROOT/"toolchain/install-port.py"))
    # Même contrat de copie que les ports header-only : aucun fichier existant
    # non attesté n'est écrasé et aucune écriture dans le sysroot actif.
    return installer["install"](files, output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        source, output = args.source.absolute(), args.output.absolute()
        guard = runpy.run_path(str(ROOT/"scripts/disk_guard.py"))
        guard["admit_build"](output.parent, 32*1024*1024)
        print(prepare(source, output), output)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Préparation SDL2 refusée : {error}\n")
