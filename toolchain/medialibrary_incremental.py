#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attestation des entrées réellement consommées par Ninja ; aucun cache d'objets."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def write_changed(path, text):
    path=path.absolute()
    if path.resolve()!=path:
        raise ValueError(f"Destination redirigée : {path}")
    if not path.is_file() or path.read_text()!=text:
        with tempfile.NamedTemporaryFile(dir=path.parent, mode="w", delete=False) as stage:
            stage.write(text)
            name=stage.name
        os.replace(name,path)
        return True
    return False


def object_path(builddir, name):
    path=(builddir/name).resolve()
    if not path.is_relative_to(builddir) or path.suffix!=".o":
        raise ValueError(f"Objet Ninja hors du build : {name}")
    return path


def dependencies(builddir, roots):
    builddir=builddir.absolute()
    out=subprocess.check_output(["ninja","-C",str(builddir),"-t","deps"],text=True)
    objects={}
    name=None
    for line in out.splitlines():
        match=re.fullmatch(r"(.+): #deps [0-9]+, deps mtime [0-9]+ \((?:VALID|STALE)\)",line)
        if match:
            name=match[1]
            object_path(builddir,name)
            if name in objects:
                raise ValueError("Objet Ninja dupliqué")
            objects[name]=[]
        elif line.startswith("    ") and name is not None:
            path=(builddir/line.strip()).resolve()
            if roots is not None and not any(path.is_relative_to(root) for root in roots):
                raise ValueError(f"Dépendance Ninja hors des entrées : {path}")
            objects[name].append(str(path))
        elif line.strip():
            raise ValueError("Journal de dépendances Ninja non reconnu")
    if not objects or any(not v for v in objects.values()):
        raise ValueError("Dépendances Ninja incomplètes")
    return objects


def snapshot(builddir, roots, archive_sha):
    objects=dependencies(builddir, roots)
    paths={p for deps in objects.values() for p in deps}
    return {"archive_sha256":archive_sha,"objects":objects,
            "files":{p:digest(Path(p)) for p in sorted(paths)},
            "object_files":{name:digest(object_path(builddir,name)) for name in sorted(objects)}}


def changed_objects(builddir, previous, roots):
    files=previous["files"]
    changed=set()
    for name,value in files.items():
        path=Path(name)
        # Une ancienne racine de fournisseur peut disparaître. Elle n'est
        # plus lue ; les objets qui l'utilisaient sont repris.
        if (path.resolve()!=path or not any(path.is_relative_to(root) for root in roots)
                or not path.is_file() or digest(path)!=value):
            changed.add(name)
    dirty=[]
    for obj,paths in previous["objects"].items():
        object_path(builddir,obj)
        if any(p not in files for p in paths):
            raise ValueError("Dépendance antérieure non attestée")
        object_hash=previous.get("object_files",{}).get(obj)
        path=object_path(builddir,obj)
        if (changed.intersection(paths) or
                (object_hash is not None and (not path.is_file() or digest(path)!=object_hash))):
            dirty.append(obj)
    return sorted(dirty)


def added_header_objects(builddir, previous, added, roots):
    """Ninja ne voit pas un ancien __has_include faux ni un nouvel en-tête masquant."""
    added={Path(p).resolve() for p in added}
    if not added:
        return []
    qualified=set()
    ordinary=set()
    for path in added:
        marker="/include/ps4-kit/"
        if marker in str(path):
            qualified.add("ps4-kit/"+str(path).split(marker,1)[1])
        else:
            ordinary.add(path.name)
    def matches(name,path):
        return (Path(name).name in ordinary or name in qualified
                or (path.parent/name).resolve() in added)
    possible=set()
    conditional=re.compile(rb"__has_include(?:_next)?\s*\(\s*([^)\n]+)\)")
    literal=re.compile(rb"^[<\"]([^>\"]+)[>\"]$")
    for name in previous["files"]:
        path=Path(name)
        if path.resolve()!=path or not any(path.is_relative_to(r) for r in roots) or not path.is_file():
            continue
        if path.name in ordinary or any(str(path).endswith("/"+q) for q in qualified):
            possible.add(name)
            continue
        for match in conditional.finditer(path.read_bytes()):
            argument=literal.fullmatch(match[1].strip())
            # Un argument construit par macro ne peut être résolu ici.
            if argument is None or matches(argument[1].decode("utf-8",errors="replace"),path):
                possible.add(name)
                break
    dirty=[]
    for obj,paths in previous["objects"].items():
        object_path(builddir,obj)
        if possible.intersection(paths):
            dirty.append(obj)
    return sorted(dirty)


def invalidate(builddir, names):
    # Modifier seulement la date d'un objet généré que Ninja va reconstruire.
    # Cela couvre les changements d'octets avec mtime identique ou restaurée.
    count=0
    for name in sorted(set(names)):
        obj=object_path(builddir,name)
        if obj.is_file():
            stat=obj.stat()
            os.utime(obj,ns=(stat.st_atime_ns,0))
            count+=1
    return count
