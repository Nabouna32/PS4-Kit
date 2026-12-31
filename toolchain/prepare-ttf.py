#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Extraire seulement le code et la notice SDL2_ttf attestés."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import tarfile

HERE=Path(__file__).resolve().parent


def read_sources(archive, lock):
    files={}
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream,"sha256").hexdigest()!=lock["archive_sha256"]:
            raise ValueError("Empreinte SDL2_ttf incorrecte")
        stream.seek(0)
        prefix="SDL2_ttf-"+lock["version"]+"/"
        with tarfile.open(fileobj=stream) as source:
            for info in source:
                if not info.name.startswith(prefix):
                    continue
                name=info.name.removeprefix(prefix)
                if name not in lock["files"]:
                    continue
                record=lock["files"][name]
                if not info.isfile() or name in files or info.size!=record["bytes"]:
                    raise ValueError("Fichier SDL2_ttf invalide : "+name)
                data=source.extractfile(info).read()
                if (hashlib.sha256(data).hexdigest()!=record["sha256"] or
                    hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()!=record["blob"]):
                    raise ValueError("Blob SDL2_ttf différent : "+name)
                files[Path(name)]=data
    if {str(name) for name in files}!=lock["files"].keys():
        raise ValueError("Sélection SDL2_ttf incomplète")
    return files


def prepare(archive, output):
    lock=json.loads((HERE/"ttf.lock.json").read_text())
    install=runpy.run_path(str(HERE/"install-port.py"))["install"]
    return install(read_sources(archive,lock),output.absolute())


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    try:
        print(prepare(args.archive,args.output))
    except (OSError,ValueError,KeyError,tarfile.TarError) as error:
        parser.exit(1,f"SDL2_ttf refusé : {error}\n")
