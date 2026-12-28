#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifier le contrat wchar_t public par les pilotes du SDK."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

PROBE = """
#if WCHAR_MAX != 65535 || WCHAR_MIN != 0
#error Limites wchar_t incoherentes
#endif
#ifndef __cplusplus
#define static_assert _Static_assert
#else
#include <cwchar>
#include <cstdint>
#include <limits>
static_assert(std::numeric_limits<wchar_t>::max() == WCHAR_MAX, "C++ max");
static_assert(!std::numeric_limits<wchar_t>::is_signed, "C++ signedness");
#endif
static_assert(sizeof(wchar_t) == 2, "wchar_t ABI");
static_assert(__WCHAR_MAX__ == WCHAR_MAX && WCHAR_MIN == 0, "C limits");
static_assert((wchar_t)-1 == WCHAR_MAX, "unsigned wchar_t");
static_assert(WINT_MAX == UINT32_MAX && WEOF == UINT32_MAX, "wint_t distinct");
static_assert(L'\\u00e9' == 0x00e9, "BMP");
static_assert(sizeof(L"\\U0001f3b5") / sizeof(wchar_t) == 3, "UTF16 pair");
"""


def check(root):
    count = 0
    with tempfile.TemporaryDirectory() as tmp:
        for mode in ("debug", "release"):
            env = dict(os.environ, PS4_KIT_MODE=mode)
            for lang, driver in (("c", "ps4-kit-cc"), ("c++", "ps4-kit-c++")):
                for order in (("stdint.h", "wchar.h"), ("wchar.h", "stdint.h")):
                    source = "".join(f"#include <{header}>\n" for header in order) + PROBE
                    for direct in (False, True):
                        command = [root / "bin" / driver, "-Werror", "-x", lang]
                        if direct:
                            command.extend(["-I", root / "include"])
                        subprocess.run(command + ["-c", "-", "-o", Path(tmp) / "probe.o"],
                                       input=source, text=True, env=env, check=True)
                        count += 1
    print(f"Limites wchar_t : {count} compilations C/C++ D/R, ordres et chemins PASS")


if __name__ == "__main__":
    check(Path(sys.argv[1]).resolve())
