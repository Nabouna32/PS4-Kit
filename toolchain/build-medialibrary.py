#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compiler MediaLibrary statique avec le LibVLC cible réel du consommateur."""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile

HERE=Path(__file__).resolve().parent
KIT=HERE.parent
ACQUIRE=runpy.run_path(str(HERE/"fetch-medialibrary-source.py"))
PATCH=HERE/"medialibrary-0.13.3-orbis-xxhash.patch"
INC=runpy.run_path(str(HERE/"medialibrary_incremental.py"))


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def sdk_manifests(sdk, old_sha):
    if not isinstance(old_sha,str) or not re.fullmatch(r"[a-f0-9]{64}",old_sha):
        raise ValueError("Identité historique SDK invalide")
    current=sdk/"sdk-manifest.json"
    new=json.loads(current.read_text())
    if digest(current)==old_sha:
        return new,new
    previous=Path.home()/".cache/ps4-kit/sdk-manifests"/(old_sha+".json")
    if not previous.is_file() or previous.is_symlink() or digest(previous)!=old_sha:
        return None,new
    return json.loads(previous.read_text()),new


def same_sdk_payload(sdk, old_sha):
    old,new=sdk_manifests(sdk,old_sha)
    contract=runpy.run_path(str(HERE/"verify-sdk-static-transition.py"))
    return old is not None and old["files"]==new["files"] and all(old.get(k)==new.get(k) for k in contract["ABI_KEYS"])


def provider_inputs(packages):
    return {p["family"]:(p["profile"],p["version"],p["manifest_sha256"],p["modules"]) for p in packages}


def verify_work(source, work, lock):
    files=ACQUIRE["inventory"](lock)
    if not work.is_dir() or work.resolve()!=work:
        raise ValueError("Copie source absente ou redirigée")
    actual=set()
    with tempfile.TemporaryDirectory() as tmp:
        tmp=Path(tmp)
        (tmp/"src").mkdir()
        shutil.copyfile(source/"src/meson.build",tmp/"src/meson.build")
        subprocess.run(["patch","-s","--fuzz=0","-p1","-i",str(PATCH)],cwd=tmp,check=True)
        for p in work.rglob("*"):
            if p.is_symlink() or not (p.is_dir() or p.is_file()):
                raise ValueError("Copie source redirigée")
            if not p.is_file():
                continue
            name=p.relative_to(work).as_posix()
            if name=="source-inventory.json":
                if json.loads(p.read_text())!=lock:
                    raise ValueError("Inventaire de copie différent")
                continue
            if name not in files:
                raise ValueError("Fichier de copie non attesté")
            expected=digest(tmp/name) if name=="src/meson.build" else files[name][3]["sha256"]
            if digest(p)!=expected:
                raise ValueError(f"Copie de source différente : {name}")
            actual.add(name)
    if actual!=files.keys():
        raise ValueError("Copie source incomplète")


def compiler_inputs(sdk):
    llvm=(sdk/"llvm-version.txt").read_text().strip().split(".")[0]
    paths={str((sdk/"bin"/name).resolve()) for name in ("ps4-kit-cc","ps4-kit-c++")}
    for name in ("clang-"+llvm,"clang++-"+llvm,"llvm-ar","llvm-strip"):
        found=shutil.which(name)
        if not found:
            raise ValueError(f"Outil LLVM absent : {name}")
        paths.add(str(Path(found).resolve()))
    return {path:digest(Path(path)) for path in sorted(paths)}


def verify_vlc_headers(vlc_build):
    vlc=vlc_build.parent
    vlc_proof=json.loads((vlc_build/"link-proof.json").read_text())
    if not re.fullmatch(r"[a-f0-9]{40}",vlc_proof["source"]):
        raise ValueError("Commit des en-têtes LibVLC invalide")
    subprocess.run(["git","-C",str(vlc),"diff","--quiet",vlc_proof["source"],"--","include"],check=True)
    if subprocess.check_output(["git","-C",str(vlc),"status","--porcelain","--","include"],text=True):
        raise ValueError("En-têtes LibVLC modifiés depuis le lien")
    # Les objets MediaLibrary dépendent du contenu des en-têtes, pas du commit
    # de documentation du consommateur.
    tree=subprocess.check_output(["git","-C",str(vlc),"ls-tree",vlc_proof["source"],"include"],text=True)
    if not tree.strip():
        raise ValueError("Arbre des en-têtes LibVLC absent")
    return hashlib.sha256(tree.encode()).hexdigest()


def provider_headers(proof,vlc_build):
    headers=[]
    directories=[Path(pcdir).parent.parent.resolve()/"include" for pcdir in proof["search_dirs"]]
    directories.extend([vlc_build/"include",vlc_build.parent/"include"])
    for directory in directories:
        for p in directory.rglob("*"):
            if p.is_file():
                headers.append(str(p.resolve()))
    return sorted(set(headers))


def fingerprints(sdk, vlc_build, mode, source_id, proof, archives):
    return {"source_inventory_sha256":source_id,"patch_sha256":digest(PATCH),
            "sdk_manifest_sha256":proof["sdk_manifest_sha256"],"mode":mode,
            "vlc_archives":{str(p):digest(p) for p in archives},
            "vlc_pc_sha256":digest(vlc_build/"lib/libvlc.pc"),
            "vlc_version_header_sha256":digest(vlc_build/"include/vlc/libvlc_version.h"),
            "vlc_headers_sha256":verify_vlc_headers(vlc_build),
            "compiler_inputs":compiler_inputs(sdk),"providers":proof["packages"],
            "provider_headers":provider_headers(proof,vlc_build)}


def roots_for(output, sdk, vlc_build, proof):
    llvm=Path(shutil.which("llvm-ar")).resolve().parent.parent
    return [output,sdk,vlc_build/"include",vlc_build.parent/"include",llvm,
            *(Path(path).parent.parent.resolve() for path in proof["search_dirs"])]


def equivalent(old,current,sdk):
    fields=("source_inventory_sha256","patch_sha256","mode","vlc_archives",
            "vlc_pc_sha256","vlc_version_header_sha256")
    # Deux champs ont été ajoutés avec l'incrémental. Leur attestation est
    # amorcée seulement lors de la reprise à entrées physiques identiques.
    return (all(old.get(k)==current[k] for k in fields)
            and all(k not in old or old[k]==current[k] for k in ("compiler_inputs","vlc_headers_sha256"))
            and provider_inputs(old["providers"])==provider_inputs(current["providers"])
            and same_sdk_payload(sdk,old["sdk_manifest_sha256"]))


def configured_proof(output, origin, archive):
    if (output/"incremental-pending.json").exists():
        raise ValueError("Compilation précédente incomplète : terminer --ensure avant le lien")
    path=output/"configuration-proof.json"
    if not path.exists():
        return origin
    current=json.loads(path.read_text())
    if (current["medialibrary_sha256"]!=digest(archive)
            or current["medialibrary_sha256"]!=origin["medialibrary_sha256"]):
        raise ValueError("Attestation de configuration différente de l'archive")
    return current


def record_configuration(output, current, archive_sha, roots, snap=None):
    builddir=output/"build"
    if snap is None:
        snap=INC["snapshot"](builddir,roots,archive_sha)
    current={**current,"medialibrary_sha256":archive_sha}
    INC["write_changed"](output/"dependency-proof.json",json.dumps(snap,indent=2)+"\n")
    INC["write_changed"](output/"configuration-proof.json",json.dumps(current,indent=2)+"\n")


def ensure_existing(source,output,sdk,vlc_build,lock,current,roots):
    origin=json.loads((output/"build-proof.json").read_text())
    archive=output/"build/src/libmedialibrary.a"
    pending=output/"incremental-pending.json"
    if pending.is_symlink():
        raise ValueError("Marqueur de reprise redirigé")
    recovering=pending.is_file()
    if recovering:
        receipt=json.loads(pending.read_text())
        if any(receipt.get(k)!=current[k] for k in ("source_inventory_sha256","patch_sha256","mode")):
            raise ValueError("Reprise d'une autre source ou d'un autre profil")
    elif not archive.is_file() or digest(archive)!=origin["medialibrary_sha256"]:
        raise ValueError("Archive existante différente")
    verify_work(source,output/"source",lock)
    previous=origin if recovering else configured_proof(output,origin,archive)
    snapshot_path=output/"dependency-proof.json"
    snap=json.loads(snapshot_path.read_text()) if snapshot_path.is_file() and not recovering else None
    if snap is not None and snap["archive_sha256"]!=origin["medialibrary_sha256"]:
        raise ValueError("Attestation des dépendances différente")
    dirty=INC["changed_objects"](output/"build",snap,roots) if snap is not None else []
    if not recovering and equivalent(previous,current,sdk) and not dirty:
        record_configuration(output,current,origin["medialibrary_sha256"],roots,
                             snap if snap is not None and "object_files" in snap else None)
        print("Archive MediaLibrary conservée :",origin["medialibrary_sha256"],
              "; origine",origin["sdk_manifest_sha256"],"; SDK actuel",current["sdk_manifest_sha256"],
              "; nouveau lien consommateur requis.")
        return None
    # Même source attestée, même mode et même emplacement. Si un outil de
    # compilation a changé, chaque objet réellement généré doit être repris.
    # Les changements de fichiers consommés n'invalident que leurs objets.
    if any(previous.get(k)!=current[k] for k in ("source_inventory_sha256","patch_sha256","mode")):
        raise ValueError("Source, patch ou profil nouveau : utiliser une nouvelle sortie")
    old_sdk,new_sdk=sdk_manifests(sdk,previous["sdk_manifest_sha256"])
    full=(snap is None or previous.get("compiler_inputs")!=current["compiler_inputs"])
    if not full:
        before=previous.get("provider_headers")
        if before is None:
            # Ancien témoin sans inventaire des en-têtes : reprendre si
            # l'ensemble des fichiers exportés ou des fournisseurs change.
            full=(old_sdk is None or old_sdk["files"].keys()!=new_sdk["files"].keys()
                  or provider_inputs(previous["providers"])!=provider_inputs(current["providers"]))
        else:
            added=set(current["provider_headers"])-set(before)
            dirty=sorted(set(dirty)|set(INC["added_header_objects"](output/"build",snap,added,roots)))
    if full:
        dirty=list(snap["objects"] if snap is not None else INC["dependencies"](output/"build",None))
    print("MediaLibrary : reprise incrémentale ; objets à invalider =",len(dirty),flush=True)
    return origin,previous,dirty,recovering


def build(source, output, sdk, vlc_build, mode, ensure=False):
    source,output,sdk,vlc_build=(x.absolute() for x in (source,output,sdk,vlc_build))
    if any(x.resolve()!=x for x in (source,output,sdk,vlc_build)) or (output.exists() and not ensure):
        raise ValueError("Chemins redirigés ou sortie déjà présente")
    if any((p/"sdk-manifest.json").exists() for p in (output,*output.parents)):
        raise ValueError("Sortie dans le SDK interdite")
    lock=json.loads(ACQUIRE["LOCK"].read_text())
    source_id=ACQUIRE["acquire"](source,lock)
    proof=json.loads(subprocess.check_output([str(KIT/"ps4-kit"),"info",str(sdk),
        "--provider","sqlite","--provider","libjpeg-turbo","--provider","xxhash",
        "--pkg-config-args",mode,"--json"],text=True))
    sdk_sha=proof["sdk_manifest_sha256"]
    if proof["mode"]!=mode or set(x["family"] for x in proof["packages"])!={"sqlite","libjpeg-turbo","xxhash"}:
        raise ValueError("Fermeture de fournisseurs différente")
    vlc=vlc_build.parent
    pc=(vlc_build/"lib/libvlc.pc").read_text()
    if ("Version: 3.0.24\n" not in pc or not (vlc/"include/vlc/vlc.h").is_file()
            or not (vlc_build/"include/vlc/libvlc_version.h").is_file()):
        raise ValueError("LibVLC 3.0.24 compilé et ses en-têtes requis")
    archives=[vlc_build/"lib/.libs/libvlc.a",vlc_build/"src/.libs/libvlccore.a"]
    if any(not a.is_file() or a.resolve()!=a for a in archives):
        raise ValueError("Archives LibVLC cible absentes ou redirigées")
    current=fingerprints(sdk,vlc_build,mode,source_id,proof,archives)
    roots=roots_for(output,sdk,vlc_build,proof)
    guard=runpy.run_path(str(KIT/"scripts/disk_guard.py"))
    guard["admit_build"](output.parent,1024*1024*1024)
    reuse=output.exists()
    work=output/"source"
    metadata=output/"pkgconfig"
    if reuse:
        state=ensure_existing(source,output,sdk,vlc_build,lock,current,roots)
        if state is None:
            return
        origin,previous,dirty,recovering=state
    else:
        output.mkdir()
        shutil.copytree(source,work)
        subprocess.run(["patch","--fuzz=0","-p1","-i",str(PATCH)],cwd=work,check=True)
        metadata.mkdir()
    pc_changed=INC["write_changed"](metadata/"libvlc.pc",
        f"Name: LibVLC control API\nDescription: VLC media player external control library\n"
        f"Version: 3.0.24\nCflags: -I{vlc_build/'include'} -I{vlc/'include'}\n"
        f"Libs: -L{archives[0].parent} -lvlc\nLibs.private: -L{archives[1].parent} -lvlccore\n")
    cross=output/"orbis.ini"
    clang_bin=Path(shutil.which("llvm-ar") or "")
    strip=Path(shutil.which("llvm-strip") or "")
    if not clang_bin.is_absolute() or not strip.is_absolute():
        raise ValueError("Outils LLVM du Kit requis dans PATH")
    search=proof["search_dirs"]+[str(metadata)]
    cross_changed=INC["write_changed"](cross,f"""
[binaries]
c = '{sdk}/bin/ps4-kit-cc'
cpp = '{sdk}/bin/ps4-kit-c++'
ar = '{clang_bin}'
strip = '{strip}'
pkg-config = '{shutil.which("pkgconf")}'

[host_machine]
system = 'orbis'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'

[properties]
needs_exe_wrapper = true
pkg_config_libdir = {search!r}
""")
    record=current
    INC["write_changed"](output/"inputs.json",json.dumps(record,indent=2)+"\n")
    env=os.environ.copy()
    env["PS4_KIT_MODE"]=mode
    for v in ("PKG_CONFIG_PATH","PKG_CONFIG_LIBDIR","PKG_CONFIG_SYSROOT_DIR","CPATH","LIBRARY_PATH",
              "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","CFLAGS","CXXFLAGS","CPPFLAGS","LDFLAGS"):
        env.pop(v,None)
    builddir=output/"build"
    if reuse:
        INC["write_changed"](output/"incremental-pending.json",json.dumps({
            **{k:current[k] for k in ("source_inventory_sha256","patch_sha256","mode")},
            "previous_medialibrary_sha256":origin["medialibrary_sha256"]},indent=2)+"\n")
    reconfigure=(not reuse or recovering or pc_changed or cross_changed or
                 provider_inputs(previous["providers"])!=provider_inputs(current["providers"]) or
                 previous.get("compiler_inputs")!=current["compiler_inputs"])
    if reconfigure:
        with (output/"configure.log").open("w") as log:
            args=["meson","setup"]
            if reuse:
                args.extend(["--reconfigure","--clearcache"])
            subprocess.run([*args,str(builddir),str(work),"--cross-file",str(cross),
                            "--default-library=static","--wrap-mode=nodownload","-Dtests=disabled",
                            "-Dlibvlc=enabled","-Dbuildtype="+mode],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
    if reuse:
        INC["invalidate"](builddir,dirty)
    with (output/"build.log").open("w") as log:
        subprocess.run(["meson","compile","-C",str(builddir),"-j","2"],env=env,
                       stdout=log,stderr=subprocess.STDOUT,check=True)
    archive=builddir/"src/libmedialibrary.a"
    if not archive.is_file() or digest(sdk/"sdk-manifest.json")!=sdk_sha or any(
            digest(p)!=record["vlc_archives"][str(p)] for p in archives):
        raise ValueError("Archive absente ou entrées de build modifiées")
    archive_sha=digest(archive)
    if not reuse or origin["medialibrary_sha256"]!=archive_sha:
        construction={**record,"medialibrary_sha256":archive_sha}
        if reuse:
            construction["previous_medialibrary_sha256"]=origin["medialibrary_sha256"]
            construction["previous_build_sdk_manifest_sha256"]=origin["sdk_manifest_sha256"]
        INC["write_changed"](output/"build-proof.json",json.dumps(construction,indent=2)+"\n")
    record_configuration(output,record,archive_sha,roots)
    if reuse:
        (output/"incremental-pending.json").unlink()
    print("Archive MediaLibrary proposée :",archive_sha,"; lien consommateur distinct.")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("source","output","sdk","vlc-build"):
        parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--mode",choices=("debug",),default="debug")
    parser.add_argument("--ensure",action="store_true",help="Réutiliser une archive aux entrées identiques")
    a=parser.parse_args()
    try:
        build(a.source,a.output,a.sdk,a.vlc_build,a.mode,a.ensure)
    except (OSError,ValueError,TypeError,KeyError,subprocess.CalledProcessError) as error:
        parser.exit(1,f"MediaLibrary : {error} ; voir les journaux de sortie\n")


if __name__=="__main__":
    main()
