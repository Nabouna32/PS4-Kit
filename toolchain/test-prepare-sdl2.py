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

    def test_logging_keeps_original_sdl_channel(self):
        text = b'''#include <orbis_log.h>
    if (orbis_log_enabled()) {
        orbis_log("SDL_ORBIS_PAD: %s", line);
    } else {
        SDL_Log("SDL_ORBIS_PAD: %s", line);
    }
'''
        result = API["adapt"]("src/joystick/orbis/SDL_sysjoystick.c", text)
        self.assertIn(b'SDL_Log("SDL_ORBIS_PAD: %s", line);', result)
        self.assertNotIn(b"orbis_log(", result)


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
