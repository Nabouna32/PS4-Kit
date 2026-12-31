#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import hashlib
import json
from pathlib import Path
import tempfile
import runpy
import unittest

API = runpy.run_path(str(Path(__file__).with_name("prepare-sdl2.py")))


class PreparationTests(unittest.TestCase):
    def test_exact_anchor(self):
        self.assertEqual(API["replace_once"]("a b c", "b", "x"), "a x c")
        for text in ("a c", "b b"):
            with self.assertRaises(ValueError):
                API["replace_once"](text, "b", "x")
        self.assertEqual(API["replace_range"]("a:first:old:last:z", "first", "last", "x:"),
                         "a:x:last:z")
        with self.assertRaises(ValueError):
            API["replace_range"]("last first", "first", "last", "x")

    def test_config_excludes_missing_header(self):
        result = API["adapt"]("include/SDL_config_orbis.h", b"#define HAVE_PTHREAD_NP_H 1\n")
        self.assertNotIn(b"#define HAVE_PTHREAD_NP_H 1", result)
        self.assertIn(b"Adaptation PS4 Kit", result)

    def test_pad_glue_uses_owned_ports(self):
        old = b"/* upstream notice */\n/* PS4 (Orbis) DualShock legacy owner */\n#endif /* SDL_JOYSTICK_ORBIS */\n"
        result = API["adapt"]("src/joystick/orbis/SDL_sysjoystick.c", old)
        self.assertIn(b"upstream notice", result)
        self.assertIn(b'SDL_Log("SDL_ORBIS_PAD: %s", line);', result)
        self.assertIn(b"ps4_kit_pad_axis", result)
        self.assertIn(b"scePadClose", result)
        self.assertIn(b"SDL_JOYSTICK_POWER_UNKNOWN", result)
        self.assertNotIn(b"scePadGetHandle", result)
        self.assertNotIn(b"orbis_log(", result)

    def test_only_orbis_mapping_removes_duplicate_back(self):
        old = b"050000004c050000c405000000000000,PS4 Controller,a:b0,b:b1,back:b9,touchpad:b9,\nother,back:b9,touchpad:b9,"
        result = API["adapt"]("src/joystick/SDL_gamecontrollerdb.h", old)
        self.assertIn(b"PS4 Controller,a:b0,b:b1,touchpad:b9,", result)
        self.assertIn(b"other,back:b9,touchpad:b9,", result)

    def test_cmake_source_maps_local_paths(self):
        source=b"target_compile_options(SDL2-static PRIVATE -Wno-declaration-after-statement)"
        result=API["adapt"]("orbis/CMakeLists.txt",source)
        self.assertTrue(result.startswith(b"# Adaptation"))
        self.assertIn(b"-ffile-prefix-map=${SDL_DIR}",result)
        self.assertIn(b"-ffile-prefix-map=${PS4_KIT_ROOT}",result)

    def test_common_egl_failures_are_orbis_only(self):
        old = """        _this->egl_data->eglBindAPI(EGL_OPENGL_ES_API);
        _this->egl_data->eglBindAPI(EGL_OPENGL_API);
SDL_GLContext SDL_EGL_CreateContext(_THIS
    _this->egl_data->eglBindAPI(_this->egl_data->apitype);

    egl_context =
        /* Delete the context */
        SDL_EGL_DeleteContext(_this, egl_context);
    if (_this->egl_data->eglBindAPI) {
        _this->egl_data->eglBindAPI(_this->egl_data->apitype);
    }
"""
        result = API["checked_egl_common"](old)
        self.assertIn("SDL_OrbisEGLAbortContext(_this, egl_context);", result)
        self.assertIn("#else\n        SDL_EGL_DeleteContext(_this, egl_context);\n#endif", result)
        self.assertEqual(result.count("Unable to bind requested EGL API"), 4)
        self.assertEqual(result.count("#ifdef SDL_VIDEO_DRIVER_ORBIS"), 6)
        with self.assertRaises(ValueError):
            API["checked_egl_common"](old.replace("SDL_EGL_DeleteContext", "missing"))

    def test_video_rejects_fallback_and_untracked_contexts(self):
        old = """ * SDL_ORBIS_KEEP_LEAKED_CONTEXTS=1 turns the reaping off (standalone reproduction test only). */
static SDL_bool orbis_contexts_overflow = SDL_FALSE; /* table full once: stop refusing untracked handles */
static const char *ORBIS_EGLErrorName(EGLint err)
/*****************************************************************************/
/* Display                                                                   */
    if (surface == EGL_NO_SURFACE) {
        /* Ask again with only colour: retrying colour-only */
    }
    ORBIS_LogChosenConfig(_this);
static void ORBIS_TrackContext(legacy)
trying fallback versions
static int ORBIS_GL_MakeCurrent
if (context && !ORBIS_IsTrackedContext(context)) {
static int ORBIS_GL_SetSwapInterval
accepted even if invalid
static int ORBIS_GL_GetSwapInterval
if (index < 0 && !orbis_contexts_overflow) {
    const char *keep = SDL_getenv("SDL_ORBIS_KEEP_LEAKED_CONTEXTS");
    const SDL_bool keep_leaked = (keep && *keep && *keep != '0') ? SDL_TRUE : SDL_FALSE;
        if (keep_leaked) {
        ORBIS_Log("window destroyed with GL context %p still alive - destroying it now
const NativeWindowType token = (NativeWindowType)(uintptr_t)1;
    /* There is only the one mode; Mesa/WSI own the video-out configuration. */
    return 0;
    if (window && context && window->driverdata) {
        surface = ((SDL_WindowData *)window->driverdata)->egl_surface;
    }
"""
        result = API["strict_video"](old)
        self.assertIn("return EGL_NO_SURFACE;", result)
        self.assertEqual(result.count("SDL_EGL_CreateContext(_this, data->egl_surface)"), 1)
        self.assertIn("maximum number of tracked GL contexts reached", result)
        self.assertIn("(NativeWindowType)KP_MESA_NATIVE_WINDOW", result)
        self.assertIn("requested display mode is not available", result)
        self.assertIn("if (!data || data->egl_surface == EGL_NO_SURFACE)", result)
        self.assertIn("only swap interval 1 is supported", result)
        for forbidden in ("orbis_contexts_overflow", "ORBIS_IsTrackedContext",
                          "trying fallback versions", "retrying colour-only",
                          "SDL_ORBIS_KEEP_LEAKED_CONTEXTS", "if (keep_leaked)"):
            self.assertNotIn(forbidden, result)
        with self.assertRaises(ValueError):
            API["strict_video"](old.replace("static int ORBIS_GL_MakeCurrent", "missing"))

    def test_audio_port_glue_uses_kit_contract(self):
        old = b"/* upstream notice */\n/* PS4 (Orbis) audio output legacy owner */\n#endif /* SDL_AUDIO_DRIVER_ORBIS */\n"
        result = API["adapt"]("src/audio/orbis/SDL_orbisaudio.c", old)
        self.assertIn(b"upstream notice", result)
        self.assertIn(b"<ps4-kit/audio_port.h>", result)
        self.assertIn(b"ps4_kit_audio_port_open", result)
        self.assertIn(b"ps4_kit_audio_port_close", result)
        self.assertIn(b"SDL_OpenedAudioDeviceDisconnected", result)
        self.assertNotIn(b"legacy owner", result)
        self.assertIn(b"sceAudioOutClose", result)

    def test_incremental_source_update_preserves_inode(self):
        def prepared(changed):
            files = {Path("include/example.h"): b"original",
                     Path("src/audio/orbis/SDL_orbisaudio.c"): changed}
            receipt = {"source_inventory_sha256": "a"*64, "files": {
                p.as_posix(): hashlib.sha256(data).hexdigest() for p,data in files.items()}}
            files[Path("ps4-kit-sdl2-prepared.json")] = json.dumps(receipt).encode()
            return files
        with tempfile.TemporaryDirectory() as work:
            output = Path(work).resolve()/"source"
            old, new = prepared(b"adaptation 1"), prepared(b"adaptation 2")
            self.assertEqual(API["sync_prepared"](old, output), "Installation terminée")
            path = output/"include/example.h"
            unchanged = path.stat()
            self.assertIn("1 fichiers inchangés", API["sync_prepared"](new, output))
            self.assertEqual(path.stat().st_ino, unchanged.st_ino)
            self.assertEqual(path.stat().st_mtime_ns, unchanged.st_mtime_ns)
            self.assertEqual(API["sync_prepared"](new, output), "Cache vérifié")
            self.assertEqual(list(output.parent.iterdir()), [output])
            altered = output/"src/audio/orbis/SDL_orbisaudio.c"
            altered.write_bytes(b"modification locale")
            with self.assertRaisesRegex(ValueError, "modifiée"):
                API["sync_prepared"](old, output)
            self.assertEqual(altered.read_bytes(), b"modification locale")


if __name__ == "__main__":
    unittest.main()
