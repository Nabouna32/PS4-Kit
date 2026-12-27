#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Extract the audited SDL2_image source subset for PS4 Kit."""
import hashlib
import json
from pathlib import Path
import runpy
import sys
import tarfile

LOCK = Path(__file__).with_name("image.lock.json")
SOURCES = (
    "IMG.c", "IMG_avif.c", "IMG_bmp.c", "IMG_gif.c", "IMG_jpg.c",
    "IMG_jxl.c", "IMG_lbm.c", "IMG_pcx.c", "IMG_png.c", "IMG_pnm.c",
    "IMG_qoi.c", "IMG_stb.c", "IMG_svg.c", "IMG_tga.c", "IMG_tif.c",
    "IMG_webp.c", "IMG_xcf.c", "IMG_xpm.c", "IMG_xv.c",
)


def prepare(archive, output):
    lock = json.loads(LOCK.read_text(encoding="utf-8"))
    root = f"{lock['component']}-{lock['version']}"
    files = {}
    selected = {f"src/{name}" for name in SOURCES}
    selected.update(("include/SDL_image.h", lock["license"]))
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != lock["sha256"]:
            raise ValueError(f"Empreinte {lock['component']} incorrecte")
        stream.seek(0)
        with tarfile.open(fileobj=stream, mode="r:gz") as source:
            for info in source:
                if not info.isfile() or not info.name.startswith(root + "/"):
                    continue
                path = Path(info.name).relative_to(root)
                relative = path.as_posix()
                if relative in selected or (path.parts[0] == "src" and path.suffix == ".h"):
                    files[path] = source.extractfile(info).read()
    expected = selected | {
        "src/miniz.h", "src/nanosvg.h", "src/nanosvgrast.h",
        "src/stb_image.h", "src/qoi.h", "src/tiny_jpeg.h",
    }
    missing = expected - {path.as_posix() for path in files}
    if missing:
        raise ValueError("Fichiers SDL2_image absents : " + ", ".join(sorted(missing)))
    license_path = Path(lock["license"])
    if hashlib.sha256(files[license_path]).hexdigest() != lock["license_sha256"]:
        raise ValueError("Empreinte de licence SDL2_image incorrecte")
    install = runpy.run_path(str(Path(__file__).with_name("install-port.py")))["install"]
    install(files, output.absolute())
    print(";".join(str(output / "src" / name) for name in SOURCES))


if __name__ == "__main__":
    try:
        prepare(Path(sys.argv[1]), Path(sys.argv[2]))
    except (OSError, ValueError, tarfile.TarError, KeyError) as error:
        sys.exit(str(error))
