#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les notices des seuls fichiers de la sélection SDL2 Orbis."""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import re
import runpy

ROOT = Path(__file__).resolve().parents[1]
FETCH = runpy.run_path(str(ROOT/"toolchain/fetch-sdl2-source.py"))
# Preserve complete C comment blocks, including the surrounding permission
# terms, plus groups of single-line comments (yuv2rgb). Do not reconstruct
# license text from copyright names alone.
COMMENTS = re.compile(rb"/\*.*?\*/|(?:^[ \t]*//[^\n]*(?:\n|$))+", re.MULTILINE | re.DOTALL)
LEGAL = re.compile(rb"copyright|SPDX-License-Identifier|public domain|licen[cs]e", re.I)
REQUIRED = (b"Sun Microsystems", b"Adrien Descamps", b"Valve Corporation",
            b"The Khronos Group", b"Jamey Sharp", b"Oracle", b"Brian Paul",
            b"VMware", b"Mark Callow", b"Alan Ott", b"Gareth McCaughan",
            b"Andreas Schiffler", b"Doug Lea", b"CC0 license")


def collect(files):
    blocks = defaultdict(set)
    for name, data in sorted(files.items()):
        if Path(name).suffix not in (".c", ".h", ".in", ".inc", ".inl"):
            continue
        for match in COMMENTS.finditer(data):
            block = match.group()
            if LEGAL.search(block):
                blocks[block].add(name)
    return blocks


def assemble(original):
    lock = json.loads(FETCH["LOCK"].read_text())
    identity = FETCH["verify"](original, lock)
    files = {name: (original/name).read_bytes() for name in lock["files"]}
    blocks = collect(files)
    notices = bytearray(b"Notices copied from locked SDL2 2.32.10 Orbis sources.\n"
                        b"Altered source is prepared by PS4 Kit; original notices are preserved.\n")
    for block, names in sorted(blocks.items(), key=lambda item: (sorted(item[1])[0], item[0])):
        notices.extend(b"\n--- " + ", ".join(sorted(names)).encode() + b" ---\n")
        notices.extend(block)
        notices.extend(b"\n")
    for marker in REQUIRED:
        if marker not in notices:
            raise ValueError(f"Notice source absente : {marker!r}")
    yuv = files["src/video/yuv2rgb/LICENSE"]
    apache = (ROOT/"toolchain/Apache-2.0.LICENSE").read_bytes()
    if b"Redistributions in binary form must reproduce" not in yuv or b"Apache License" not in apache:
        raise ValueError("Texte de licence externe incomplet")
    return {"LICENSE.txt": files["LICENSE.txt"],
            "yuv2rgb-LICENSE.txt": yuv,
            "Apache-2.0.txt": apache,
            "source-notices.txt": bytes(notices),
            "PS4-Kit-LICENSE.txt": (ROOT/"LICENSE").read_bytes(),
            "source-inventory.txt": (identity+"\n").encode()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    args = parser.parse_args()
    try:
        for name, data in assemble(args.original.absolute()).items():
            print(hashlib.sha256(data).hexdigest(), len(data), name)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Notices SDL2 refusées : {error}\n")
