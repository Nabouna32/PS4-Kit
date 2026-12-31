#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préparer une unique copie de travail SDL2 Orbis depuis les blobs verrouillés."""
import argparse
import hashlib
import json
import os
import re
import tempfile
from pathlib import Path
import runpy
import shutil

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


def strict_video(text):
    """Refuser les demandes EGL non satisfaites et les contextes non suivis."""
    text = replace_once(text,
        " * SDL_ORBIS_KEEP_LEAKED_CONTEXTS=1 turns the reaping off (standalone reproduction test only). */",
        " * The Kit always reaps tracked contexts; there is no leak opt-out. */")
    text = replace_once(text,
        "static SDL_bool orbis_contexts_overflow = SDL_FALSE; /* table full once: stop refusing untracked handles */\n", "")
    text = replace_range(text, "static const char *ORBIS_EGLErrorName(EGLint err)",
                         "/*****************************************************************************/\n/* Display                                                                   */", "")
    text = replace_range(text, "    if (surface == EGL_NO_SURFACE) {\n        /* Ask again with only colour:",
                         "    ORBIS_LogChosenConfig(_this);", """    if (surface == EGL_NO_SURFACE) {
        ORBIS_Log("eglCreateWindowSurface FAILED: %s", SDL_GetError());
        return EGL_NO_SURFACE;
    }

""")
    text = replace_range(text, "static void ORBIS_TrackContext(", "static int ORBIS_GL_MakeCurrent", """static int ORBIS_FreeContextIndex(void)
{
    int i;
    for (i = 0; i < ORBIS_MAX_CONTEXTS; ++i) {
        if (!orbis_contexts[i].context) {
            return i;
        }
    }
    return -1;
}

static SDL_GLContext ORBIS_GL_CreateContext(_THIS, SDL_Window *window)
{
    SDL_WindowData *data = (SDL_WindowData *)window->driverdata;
    SDL_GLContext ctx;
    const int index = ORBIS_FreeContextIndex();

    if (!data || data->egl_surface == EGL_NO_SURFACE) {
        SDL_SetError("orbis: window has no EGL surface");
        return NULL;
    }
    if (index < 0) {
        SDL_SetError("orbis: maximum number of tracked GL contexts reached");
        return NULL;
    }
    ctx = SDL_EGL_CreateContext(_this, data->egl_surface);
    if (!ctx) {
        ORBIS_Log("eglCreateContext FAILED: %s", SDL_GetError());
        return NULL;
    }
    orbis_contexts[index].context = ctx;
    orbis_contexts[index].window = window;
    ORBIS_LogGLStrings(_this);
    return ctx;
}

""")
    text = replace_once(text, "if (context && !ORBIS_IsTrackedContext(context)) {",
                        "if (context && ORBIS_FindContext(context) < 0) {")
    text = replace_range(text, "static int ORBIS_GL_SetSwapInterval", "static int ORBIS_GL_GetSwapInterval", """static int ORBIS_GL_SetSwapInterval(_THIS, int interval)
{
    if (interval != 1) {
        return SDL_SetError("orbis: only swap interval 1 is supported");
    }
    orbis_swap_interval = 1;
    return 0;
}

""")
    text = replace_once(text, "if (index < 0 && !orbis_contexts_overflow) {",
                        "if (index < 0) {")
    text = replace_once(text,
        '    const char *keep = SDL_getenv("SDL_ORBIS_KEEP_LEAKED_CONTEXTS");\n'
        "    const SDL_bool keep_leaked = (keep && *keep && *keep != '0') ? SDL_TRUE : SDL_FALSE;\n", "")
    text = replace_range(text, "        if (keep_leaked) {",
                         '        ORBIS_Log("window destroyed with GL context %p still alive - destroying it now', "")
    text = replace_once(text,
        "const NativeWindowType token = (NativeWindowType)(uintptr_t)1;",
        "const NativeWindowType token = (NativeWindowType)KP_MESA_NATIVE_WINDOW;")
    text = replace_once(text,
        "    /* There is only the one mode; Mesa/WSI own the video-out configuration. */\n    return 0;",
        """    if (!mode || mode->w != display->current_mode.w || mode->h != display->current_mode.h ||
        (mode->format != SDL_PIXELFORMAT_UNKNOWN && mode->format != display->current_mode.format) ||
        (mode->refresh_rate && mode->refresh_rate != display->current_mode.refresh_rate)) {
        return SDL_SetError("orbis: requested display mode is not available");
    }
    return 0;""")
    text = replace_once(text,
        "    if (window && context && window->driverdata) {\n"
        "        surface = ((SDL_WindowData *)window->driverdata)->egl_surface;\n"
        "    }",
        """    if (window && context) {
        SDL_WindowData *data = (SDL_WindowData *)window->driverdata;
        if (!data || data->egl_surface == EGL_NO_SURFACE) {
            return SDL_SetError("orbis: window has no EGL surface");
        }
        surface = data->egl_surface;
    }""")
    if any(token in text for token in ("orbis_contexts_overflow", "ORBIS_IsTrackedContext", "SDL_ORBIS_KEEP_LEAKED_CONTEXTS",
                                       "trying fallback versions", "retrying colour-only")):
        raise ValueError("Repli EGL ou suivi dégradé encore présent")
    return text


def checked_egl_common(text):
    """Les branches non-Orbis restent celles de SDL officiel."""
    text = replace_once(text, "SDL_GLContext SDL_EGL_CreateContext(_THIS",
        """#ifdef SDL_VIDEO_DRIVER_ORBIS
/* Cleanup contract implemented by the Orbis driver, not a public SDL ABI. */
extern void SDL_OrbisEGLAbortContext(_THIS, EGLContext context);
#endif

SDL_GLContext SDL_EGL_CreateContext(_THIS""")
    for api in ("EGL_OPENGL_ES_API", "EGL_OPENGL_API"):
        old = f"        _this->egl_data->eglBindAPI({api});"
        text = replace_once(text, old, f"""#ifdef SDL_VIDEO_DRIVER_ORBIS
        if (!_this->egl_data->eglBindAPI({api})) {{
            return SDL_EGL_SetError("Unable to bind requested EGL API", "eglBindAPI");
        }}
#else
{old}
#endif""")
    text = replace_once(text,
        "    _this->egl_data->eglBindAPI(_this->egl_data->apitype);\n\n    egl_context =",
        """#ifdef SDL_VIDEO_DRIVER_ORBIS
    if (!_this->egl_data->eglBindAPI(_this->egl_data->apitype)) {
        SDL_EGL_SetError("Unable to bind requested EGL API", "eglBindAPI");
        return NULL;
    }
#else
    _this->egl_data->eglBindAPI(_this->egl_data->apitype);
#endif

    egl_context =""")
    text = replace_once(text, "        /* Delete the context */\n        SDL_EGL_DeleteContext(_this, egl_context);",
        """        /* Delete the context */
#ifdef SDL_VIDEO_DRIVER_ORBIS
        SDL_OrbisEGLAbortContext(_this, egl_context);
#else
        SDL_EGL_DeleteContext(_this, egl_context);
#endif""")
    text = replace_once(text,
        "    if (_this->egl_data->eglBindAPI) {\n        _this->egl_data->eglBindAPI(_this->egl_data->apitype);\n    }",
        """    if (_this->egl_data->eglBindAPI) {
#ifdef SDL_VIDEO_DRIVER_ORBIS
        if (!_this->egl_data->eglBindAPI(_this->egl_data->apitype)) {
            return SDL_EGL_SetError("Unable to bind requested EGL API", "eglBindAPI");
        }
#else
        _this->egl_data->eglBindAPI(_this->egl_data->apitype);
#endif
    }""")
    return text


def checked_teardown(text):
    fragment = (ROOT/"toolchain/sdl2-egl-teardown.inc").read_text()
    text = replace_range(text, "static void ORBIS_GL_UnloadLibrary", "static void *ORBIS_GL_GetProcAddress", "")
    text = replace_range(text, "static int ORBIS_GL_MakeCurrent", "static int ORBIS_GL_SetSwapInterval", "")
    text = replace_range(text, "static void ORBIS_GL_DeleteContext", "static int ORBIS_CreateWindow(_THIS", "")
    text = replace_range(text, "static void ORBIS_DestroyWindow", "/* Notifications natives de cycle de vie", "")
    text = replace_once(text, "static int ORBIS_GL_LoadLibrary(_THIS", fragment+"\n\nstatic int ORBIS_GL_LoadLibrary(_THIS")
    text = replace_once(text, "    EGLDisplay dpy;\n\n    if (SDL_EGL_LoadLibrary",
        '''    EGLDisplay dpy;
    if (orbis_egl_quarantined) {
        return SDL_SetError("orbis: graphics ownership uncertain; restart the process");
    }
    if (_this->egl_data) {
        return SDL_SetError("orbis: EGL already initialized");
    }

    if (SDL_EGL_LoadLibrary''')
    text = replace_once(text, '        ORBIS_Log("EGL load/initialize FAILED: %s", SDL_GetError());',
        '        ORBIS_EGLAbortLoad(_this);\n        ORBIS_Log("EGL load/initialize FAILED: %s", SDL_GetError());')
    text = replace_once(text, "    EGLSurface surface = SDL_EGL_CreateSurface(_this, token);",
        '''    EGLSurface surface;
    if (ORBIS_RequireEGL(_this) < 0) {
        return EGL_NO_SURFACE;
    }
    surface = SDL_EGL_CreateSurface(_this, token);''')
    text = replace_once(text, "    if (!data || data->egl_surface == EGL_NO_SURFACE) {\n        SDL_SetError",
        "    if (ORBIS_RequireEGL(_this) < 0) {\n        return NULL;\n    }\n    if (!data || data->egl_surface == EGL_NO_SURFACE) {\n        SDL_SetError")
    text = replace_once(text, "    int ret;\n\n    if (!data || data->egl_surface == EGL_NO_SURFACE) {",
        "    int ret;\n\n    if (ORBIS_RequireEGL(_this) < 0) {\n        return -1;\n    }\n    if (!data || data->egl_surface == EGL_NO_SURFACE) {")
    text = replace_once(text, "    if (orbis_window && orbis_window != window) {",
        '''    if (orbis_egl_quarantined) {
        return SDL_SetError("orbis: graphics ownership uncertain; restart the process");
    }
    if (orbis_window && orbis_window != window) {''')
    return text


def adapt(name, data):
    text = data.decode("utf-8")
    if name == "include/SDL_config_orbis.h":
        text = replace_once(text, "#define HAVE_PTHREAD_NP_H 1",
                            "/* PS4 Kit ne fournit pas pthread_np.h. */")
    elif name == "src/audio/orbis/SDL_orbisaudio.c":
        fragment = (ROOT/"toolchain/sdl2-audio-orbis.inc").read_text()
        text = replace_range(text, "/* PS4 (Orbis) audio output",
                             "#endif /* SDL_AUDIO_DRIVER_ORBIS */", fragment+"\n\n")
    elif name == "src/joystick/orbis/SDL_sysjoystick.c":
        fragment = (ROOT/"toolchain/sdl2-pad-orbis.inc").read_text()
        text = replace_range(text, "/* PS4 (Orbis) DualShock",
                             "#endif /* SDL_JOYSTICK_ORBIS */", fragment+"\n")
    elif name == "src/joystick/SDL_gamecontrollerdb.h":
        text = replace_once(text,
            "050000004c050000c405000000000000,PS4 Controller,a:b0,b:b1,back:b9,",
            "050000004c050000c405000000000000,PS4 Controller,a:b0,b:b1,")
    elif name == "orbis/CMakeLists.txt":
        text = replace_once(text,
            "target_compile_options(SDL2-static PRIVATE -Wno-declaration-after-statement)",
            """if(NOT DEFINED PS4_KIT_ROOT)
  message(FATAL_ERROR "PS4 Kit toolchain required")
endif()
get_filename_component(_compiler_bin "${CMAKE_C_COMPILER}" DIRECTORY)
get_filename_component(_compiler_root "${_compiler_bin}" DIRECTORY)
target_compile_options(SDL2-static PRIVATE -Wno-declaration-after-statement
  "-ffile-prefix-map=${SDL_DIR}=/usr/src/SDL2-2.32.10"
  "-ffile-prefix-map=${CMAKE_CURRENT_BINARY_DIR}=/usr/src/SDL2-build"
  "-ffile-prefix-map=${PS4_KIT_ROOT}=/usr/src/PS4-Kit"
  "-ffile-prefix-map=${_compiler_root}=/usr/src/LLVM")""")
        return ("# Adaptation PS4 Kit : voir toolchain/prepare-sdl2.py et issue #791.\n"+text).encode("utf-8")
    elif name == "src/video/SDL_egl.c":
        text = checked_egl_common(text)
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
        text = checked_teardown(strict_video(text))
    else:
        raise ValueError("Source d'adaptation SDL2 inconnue")
    if "orbis_log(" in text or "orbis_log_enabled(" in text or "ORBIS_sceSystemService" in text:
        raise ValueError("Dépendance au SDK tiers encore présente")
    return (NOTICE + text).encode("utf-8")


ADAPTED = {"include/SDL_config_orbis.h", "src/audio/orbis/SDL_orbisaudio.c",
           "src/joystick/orbis/SDL_sysjoystick.c", "src/joystick/SDL_gamecontrollerdb.h",
           "src/video/SDL_egl.c", "src/video/orbis/SDL_orbisvideo.c", "orbis/CMakeLists.txt"}
GENERATED_KIT_HEADERS = {"include/ps4-kit/audio_port.h"}


def prepared_files(source):
    lock = json.loads(FETCH["LOCK"].read_text())
    identity = FETCH["verify"](source, lock)
    files = {Path(name): (source/name).read_bytes() for name in lock["files"]}
    for name in ADAPTED:
        files[Path(name)] = adapt(name, files[Path(name)])
    # Témoin candidat : le contrat générique vit dans le Kit et sera exporté
    # dans le SDK qualifié. Ne pas redistribuer cette copie dans le port SDL.
    for name in GENERATED_KIT_HEADERS:
        files[Path(name)] = (ROOT/"runtime"/Path(name).relative_to("include")).read_bytes()
    receipt = {"source_inventory_sha256": identity, "files": {
        path.as_posix(): hashlib.sha256(data).hexdigest() for path,data in sorted(files.items())}}
    files[Path("ps4-kit-sdl2-prepared.json")] = (json.dumps(receipt, sort_keys=True, indent=2)+"\n").encode()
    return files



def digest(data):
    return hashlib.sha256(data).hexdigest()


RECEIPT = Path("ps4-kit-sdl2-prepared.json")


def verify_previous(output, expected):
    """Refuser les fichiers inconnus, même si une ancienne préparation existe."""
    if not output.is_dir() or output.resolve() != output:
        raise ValueError("Source préparée absente ou redirigée")
    receipt = output/RECEIPT
    if not receipt.is_file() or receipt.resolve() != receipt:
        raise ValueError("Reçu préparé absent ou redirigé")
    raw = receipt.read_bytes()
    record = json.loads(raw)
    if not isinstance(record, dict):
        raise ValueError("Reçu préparé invalide")
    entries = record.get("files")
    identity = record.get("source_inventory_sha256")
    if (not isinstance(entries, dict) or not isinstance(identity, str) or not re.fullmatch(r"[a-f0-9]{64}", identity)
            or not entries or not entries.keys() <= {p.as_posix() for p in expected if p != RECEIPT}):
        raise ValueError("Reçu de préparation incohérent")
    paths = list(output.rglob("*"))
    if any(p.is_symlink() or not (p.is_dir() or p.is_file()) for p in paths):
        raise ValueError("Entrée préparée non régulière")
    names = {p.relative_to(output).as_posix() for p in paths if p.is_file()}
    if names != entries.keys() | {RECEIPT.as_posix()}:
        raise ValueError("Inventaire préparé non attesté")
    hashes = {}
    for name, value in entries.items():
        path = Path(name)
        if not isinstance(value, str) or not re.fullmatch(r"[a-f0-9]{64}", value) or path.is_absolute() or ".." in path.parts:
            raise ValueError("Chemin ou empreinte préparée invalide")
        found = digest((output/path).read_bytes())
        if found != value:
            raise ValueError("Source préparée modifiée : " + name)
        # Hors adaptation explicitement versionnée, la source doit rester
        # identique au blob original de la sélection courante.
        if name not in ADAPTED | GENERATED_KIT_HEADERS and value != digest(expected[path]):
            raise ValueError("Source originale différente : " + name)
        hashes[path] = found
    hashes[RECEIPT] = digest(raw)
    return hashes


def sync_prepared(files, output):
    installer = runpy.run_path(str(ROOT/"toolchain/install-port.py"))
    if not output.exists() and not output.is_symlink():
        return installer["install"](files, output)
    if output.resolve() != output or any(
            (parent/"sdk-manifest.json").exists() for parent in (output, *output.parents)):
        raise ValueError("Destination redirigée ou intégrée au SDK")
    previous = verify_previous(output, files)
    desired = {path: digest(data) for path, data in files.items()}
    if previous == desired:
        return "Cache vérifié"
    # Échange atomique de deux inventaires exacts sous garde. Les fichiers
    # inchangés sont des liens physiques du même inode, pas des copies.
    tmp = Path(tempfile.mkdtemp(prefix=".sdl2-prepare-", dir=output.parent))
    exchanged = False
    checked = False
    try:
        stage = tmp/"source"
        stage.mkdir()
        unchanged = 0
        for path, data in files.items():
            dest = stage/path
            dest.parent.mkdir(parents=True, exist_ok=True)
            if previous.get(path) == desired[path]:
                os.link(output/path, dest, follow_symlinks=False)
                unchanged += 1
            else:
                with dest.open("xb") as stream:
                    stream.write(data)
        if not installer["check_destination"](files, stage):
            raise ValueError("Candidat de préparation incomplet")
        if verify_previous(output, files) != previous:
            raise ValueError("Préparation modifiée pendant la mise à jour")
        exchange = runpy.run_path(str(ROOT/"scripts/promote-sdk.py"))["exchange"]
        exchanged = True  # En cas d'échec ambigu, conserver les deux inventaires.
        exchange(output, stage, True)
        if not installer["check_destination"](files, output):
            raise ValueError("Préparation publiée incomplète")
        checked = True
        return f"Préparation actualisée : {unchanged} fichiers inchangés, {len(files)-unchanged} remplacés ou ajoutés"
    except (OSError, ValueError) as error:
        if exchanged and not checked:
            raise ValueError(f"Échange à vérifier, inventaire temporaire conservé : {tmp}") from error
        raise
    finally:
        if not exchanged or checked:
            shutil.rmtree(tmp)



def prepare(source, output):
    return sync_prepared(prepared_files(source), output)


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
