#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Extract the pinned FreeType sources outside the SDK."""
import hashlib
import json
from pathlib import Path
import runpy
import sys
import tarfile


def prepare(archive, output, profile="autonomous"):
    lock = json.loads(Path(__file__).with_name("freetype.lock.json").read_text())
    root = "freetype-" + lock["version"]
    files = {}
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != lock["sha256"]:
            raise ValueError("Empreinte FreeType incorrecte")
        stream.seek(0)
        with tarfile.open(fileobj=stream, mode="r:xz") as source:
            for info in source:
                if not info.isfile() or not info.name.startswith(root + "/"):
                    continue
                path = Path(info.name).relative_to(root)
                if (path.parts[0] in ("include", "src") or
                        str(path) in ("LICENSE.TXT", "docs/FTL.TXT", "docs/GPLv2.TXT")):
                    files[path] = source.extractfile(info).read()
    if hashlib.sha256(files[Path("docs/FTL.TXT")]).hexdigest() != lock["ftl_sha256"]:
        raise ValueError("Licence FreeType incorrecte")
    if profile in ("rich-bootstrap", "rich-final"):
        option_path = Path("include/freetype/config/ftoption.h")
        text = files[option_path].decode("utf-8")
        options = ["SYSTEM_ZLIB", "USE_BZIP2", "USE_PNG", "USE_BROTLI"]
        if profile == "rich-final":
            options.append("USE_HARFBUZZ")
        for option in options:
            needle = f"/* #define FT_CONFIG_OPTION_{option} */"
            if text.count(needle) != 1:
                raise ValueError(f"Option FreeType amont inattendue : {option}")
            text = text.replace(needle, f"#define FT_CONFIG_OPTION_{option}", 1)
        files[option_path] = text.encode("utf-8")
    elif profile != "autonomous":
        raise ValueError("Profil FreeType inconnu")
    install = runpy.run_path(str(Path(__file__).with_name("install-port.py")))["install"]
    install(files, output.absolute())


if __name__ == "__main__":
    try:
        prepare(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3] if len(sys.argv) > 3 else "autonomous")
    except (OSError, ValueError, tarfile.TarError, KeyError) as error:
        sys.exit(str(error))
