#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préserver les dates des artefacts identiques lors d'un échange qualifié."""

import hashlib
import os
from pathlib import Path, PurePosixPath
import re
import stat
import time


def require(condition, message):
    if not condition:
        raise ValueError(message)


def checksum(metadata):
    value = metadata["sha256"] if isinstance(metadata, dict) else metadata
    require(isinstance(value, str) and re.fullmatch(r"[a-f0-9]{64}", value),
            "Empreinte de promotion invalide")
    return value


def file_at(root, name):
    rel = PurePosixPath(name)
    require(not rel.is_absolute() and ".." not in rel.parts
            and rel.parts and rel.as_posix() == name,
            "Chemin de promotion non canonique")
    path = root / rel
    require(path.resolve() == path, f"Artefact redirigé : {name}")
    return path


def checked_stat(stream, root, metadata):
    info = os.fstat(stream.fileno())
    require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1
            and info.st_uid == os.getuid() and info.st_dev == root.stat().st_dev,
            "Artefact de promotion non régulier, partagé ou hors volume")
    require(hashlib.file_digest(stream, "sha256").hexdigest() == checksum(metadata),
            "Contenu d'artefact changé avant promotion")
    after = os.fstat(stream.fileno())
    require((after.st_ino, after.st_size, after.st_mtime_ns, after.st_mode)
            == (info.st_ino, info.st_size, info.st_mtime_ns, info.st_mode),
            "Artefact modifié pendant sa lecture")
    return info


def synchronize(old, candidate, old_files, candidate_files):
    """Ne toucher qu'au candidat : mêmes entrées, mêmes dates ; autres, date actuelle."""
    require(isinstance(old, Path) and isinstance(candidate, Path)
            and old.is_dir() and candidate.is_dir()
            and old.resolve() == old and candidate.resolve() == candidate
            and old != candidate
            and old.stat().st_dev == candidate.stat().st_dev,
            "Racines de promotion non canoniques ou volumes différents")
    preserved = refreshed = 0
    now = time.time_ns()
    for name in sorted(candidate_files):
        metadata = candidate_files[name]
        same = old_files.get(name) == metadata
        old_info = None
        if same:
            with os.fdopen(os.open(file_at(old, name), os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
                old_info = checked_stat(stream, old, metadata)
        with os.fdopen(os.open(file_at(candidate, name), os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
            info = checked_stat(stream, candidate, metadata)
            if old_info is not None and stat.S_IMODE(old_info.st_mode) == stat.S_IMODE(info.st_mode):
                mtime = old_info.st_mtime_ns
                preserved += 1
            else:
                mtime = now
                refreshed += 1
            os.utime(stream.fileno(), ns=(info.st_atime_ns, mtime))
            require(os.fstat(stream.fileno()).st_mtime_ns == mtime,
                    "Date d'artefact non préservée ou résolution insuffisante")
    return {"mtime_preserved": preserved, "mtime_refreshed": refreshed}
