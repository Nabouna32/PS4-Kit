#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Resolve explicit provider roots for the optional FFmpeg rich profile."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
if len(sys.argv)!=4:
    raise SystemExit("Usage: resolve-ffmpeg-rich.py MODE SDK SPEC")
mode,sdk,spec=sys.argv[1:]
sdk=Path(sdk).resolve(strict=True)
lock=json.loads(Path(__file__).with_name("ffmpeg-rich.lock.json").read_text())
digest=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
if mode not in lock["providers"] or digest(sdk/"sdk-manifest.json")!=lock["sdk_manifest_sha256"]:
    raise SystemExit("Profil SDK FFmpeg riche différent")
roots=json.loads(Path(spec).read_text())
expected=lock["providers"][mode]
if roots.keys()!=expected.keys():
    raise SystemExit("Ensemble de fournisseurs FFmpeg riche différent")
for name,path in sorted(roots.items()):
    p=Path(path).resolve(strict=True)
    if not re.fullmatch(r"/[A-Za-z0-9._/-]+",str(p)):
        raise SystemExit(f"Chemin de fournisseur incompatible : {name}")
    if name=="zlib" and mode!="host":
        if p!=sdk:
            raise SystemExit("zlib cible doit être celle du SDK exact")
    else:
        manifest=p/"share"/f"{name}-artifacts.sha256"
        if digest(manifest)!=expected[name]:
            raise SystemExit(f"Manifeste fournisseur différent : {name}")
        subprocess.run(["sha256sum","--quiet","-c",str(manifest)],cwd=p,check=True)
    print(name,p)
