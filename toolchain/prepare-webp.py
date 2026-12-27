#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Extract the pinned WebP decoder and demux sources outside the SDK."""
import hashlib
import json
from pathlib import Path
import runpy
import sys
import tarfile


def prepare(archive, output):
    lock = json.loads(Path(__file__).with_name("webp.lock.json").read_text())
    root = "libwebp-" + lock["version"]
    files = {}
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != lock["sha256"]:
            raise ValueError("Empreinte WebP incorrecte")
        stream.seek(0)
        with tarfile.open(fileobj=stream, mode="r:gz") as source:
            for info in source:
                if not info.isfile() or not info.name.startswith(root + "/"):
                    continue
                path = Path(info.name).relative_to(root)
                if ((path.parts[0] == "src" and path.suffix in (".c", ".h"))
                        or str(path) in ("COPYING", "PATENTS", "AUTHORS")):
                    files[path] = source.extractfile(info).read()
    for name, key in (("COPYING", "license_sha256"), ("PATENTS", "patents_sha256")):
        if hashlib.sha256(files[Path(name)]).hexdigest() != lock[key]:
            raise ValueError("Notice WebP incorrecte")
    install = runpy.run_path(str(Path(__file__).with_name("install-port.py")))["install"]
    install(files, output.absolute())


if __name__ == "__main__":
    try:
        prepare(Path(sys.argv[1]), Path(sys.argv[2]))
    except (OSError, ValueError, tarfile.TarError, KeyError) as error:
        sys.exit(str(error))
