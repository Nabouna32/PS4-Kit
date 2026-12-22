#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Extraire uniquement les fichiers du profil statique retenu."""
import hashlib
from pathlib import Path
import runpy
import sys
import tarfile

SHA256 = "938dff531d00ace2296557a6599abe6f34599e2f34f0a4a08a397e2ccac8b8f7"
ROOT = "SDL2_mixer-2.8.2"
SOURCES = ("effect_position", "effect_stereoreverse", "effects_internal", "mixer", "music", "utils")
CODECS = ("load_aiff", "load_voc", "mp3utils", "remap_channels", "music_wav",
          "music_ogg", "music_flac", "music_opus", "music_minimp3")


def prepare(archive, output):
    files = {}
    paths = [f"src/{name}.c" for name in SOURCES] + [f"src/codecs/{name}.c" for name in CODECS]
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != SHA256:
            raise ValueError("Empreinte SDL2_mixer incorrecte")
        stream.seek(0)
        with tarfile.open(fileobj=stream) as source:
            for info in source:
                if not info.isfile():
                    continue
                path = Path(info.name).relative_to(ROOT)
                if (str(path) in paths or str(path) in ("LICENSE.txt", "src/codecs/native_midi/native_midi.h", "src/codecs/minimp3/LICENSE")
                        or (path.suffix == ".h" and str(path.parent) in
                            ("include", "src", "src/codecs", "src/codecs/minimp3"))):
                    files[path] = source.extractfile(info).read()
    install = runpy.run_path(str(Path(__file__).with_name("install-port.py")))["install"]
    install(files, output.absolute())
    print(";".join(str(output / path) for path in paths))


if __name__ == "__main__":
    try:
        prepare(Path(sys.argv[1]), Path(sys.argv[2]))
    except (OSError, ValueError, tarfile.TarError) as error:
        sys.exit(str(error))
