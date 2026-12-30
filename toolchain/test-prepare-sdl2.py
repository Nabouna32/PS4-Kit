#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
from pathlib import Path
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
        orbis_log("SDL_ORBIS_AUDIO: %s", line);
    } else {
        SDL_Log("SDL_ORBIS_AUDIO: %s", line);
    }
'''
        result = API["adapt"]("src/audio/orbis/SDL_orbisaudio.c", text)
        self.assertIn(b'SDL_Log("SDL_ORBIS_AUDIO: %s", line);', result)
        self.assertNotIn(b"orbis_log(", result)


if __name__ == "__main__":
    unittest.main()
