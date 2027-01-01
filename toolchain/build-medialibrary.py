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


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def same_sdk_payload(sdk, old_sha):
    if not isinstance(old_sha,str) or not re.fullmatch(r"[a-f0-9]{64}",old_sha):
        raise ValueError("Identité historique SDK invalide")
    current=sdk/"sdk-manifest.json"
    if digest(current)==old_sha:
        return True
    previous=Path.home()/".cache/ps4-kit/sdk-manifests"/(old_sha+".json")
    if not previous.is_file() or previous.is_symlink() or digest(previous)!=old_sha:
        return False
    old,new=json.loads(previous.read_text()),json.loads(current.read_text())
    contract=runpy.run_path(str(HERE/"verify-sdk-static-transition.py"))
    return old["files"]==new["files"] and all(old.get(k)==new.get(k) for k in contract["ABI_KEYS"])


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


def ensure_existing(source,output,sdk,vlc_build,mode,source_id,lock,proof,archives):
    old=json.loads((output/"build-proof.json").read_text())
    archive=output/"build/src/libmedialibrary.a"
    if digest(archive)!=old["medialibrary_sha256"]:
        raise ValueError("Archive existante différente")
    verify_work(source,output/"source",lock)
    vlc=vlc_build.parent
    vlc_proof=json.loads((vlc_build/"link-proof.json").read_text())
    # Les en-têtes source correspondent au commit réellement lié par VLC ;
    # un commit de documentation n'en modifie pas le contenu.
    subprocess.run(["git","-C",str(vlc),"diff","--quiet",vlc_proof["source"],"--","include"],check=True)
    if subprocess.check_output(["git","-C",str(vlc),"status","--porcelain","--","include"],text=True):
        raise ValueError("En-têtes LibVLC modifiés")
    current={"source_inventory_sha256":source_id,"patch_sha256":digest(PATCH),
             "mode":mode,"vlc_archives":{str(p):digest(p) for p in archives},
             "vlc_pc_sha256":digest(vlc_build/"lib/libvlc.pc"),
             "vlc_version_header_sha256":digest(vlc_build/"include/vlc/libvlc_version.h")}
    if (any(old.get(k)!=v for k,v in current.items()) or
            provider_inputs(old["providers"])!=provider_inputs(proof["packages"]) or
            not same_sdk_payload(sdk,old["sdk_manifest_sha256"])):
        raise ValueError("Entrées physiques modifiées : construction neuve nécessaire")
    print("Archive MediaLibrary conservée :",old["medialibrary_sha256"],
          "; origine",old["sdk_manifest_sha256"],"; SDK actuel",proof["sdk_manifest_sha256"],
          "; nouveau lien consommateur requis.")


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
    if output.exists():
        return ensure_existing(source,output,sdk,vlc_build,mode,source_id,lock,proof,archives)
    guard=runpy.run_path(str(KIT/"scripts/disk_guard.py"))
    guard["admit_build"](output.parent,1024*1024*1024)
    output.mkdir()
    work=output/"source"
    shutil.copytree(source,work)
    subprocess.run(["patch","--fuzz=0","-p1","-i",str(PATCH)],cwd=work,check=True)
    metadata=output/"pkgconfig"
    metadata.mkdir()
    (metadata/"libvlc.pc").write_text(
        f"Name: LibVLC control API\nDescription: VLC media player external control library\n"
        f"Version: 3.0.24\nCflags: -I{vlc_build/'include'} -I{vlc/'include'}\n"
        f"Libs: -L{archives[0].parent} -lvlc\nLibs.private: -L{archives[1].parent} -lvlccore\n")
    cross=output/"orbis.ini"
    clang_bin=Path(shutil.which("llvm-ar") or "")
    strip=Path(shutil.which("llvm-strip") or "")
    if not clang_bin.is_absolute() or not strip.is_absolute():
        raise ValueError("Outils LLVM du Kit requis dans PATH")
    search=proof["search_dirs"]+[str(metadata)]
    cross.write_text(f"""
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
    record={"source_inventory_sha256":source_id,"patch_sha256":digest(PATCH),
            "sdk_manifest_sha256":sdk_sha,"mode":mode,
            "vlc_archives":{str(p):digest(p) for p in archives},
            "vlc_pc_sha256":digest(vlc_build/"lib/libvlc.pc"),
            "vlc_version_header_sha256":digest(vlc_build/"include/vlc/libvlc_version.h"),
            "providers":proof["packages"]}
    (output/"inputs.json").write_text(json.dumps(record,indent=2)+"\n")
    env=os.environ.copy()
    env["PS4_KIT_MODE"]=mode
    for v in ("PKG_CONFIG_PATH","PKG_CONFIG_LIBDIR","PKG_CONFIG_SYSROOT_DIR","CPATH","LIBRARY_PATH",
              "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","CFLAGS","CXXFLAGS","CPPFLAGS","LDFLAGS"):
        env.pop(v,None)
    builddir=output/"build"
    with (output/"configure.log").open("w") as log:
        subprocess.run(["meson","setup",str(builddir),str(work),"--cross-file",str(cross),
                        "--default-library=static","--wrap-mode=nodownload","-Dtests=disabled",
                        "-Dlibvlc=enabled","-Dbuildtype="+mode],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
    with (output/"build.log").open("w") as log:
        subprocess.run(["meson","compile","-C",str(builddir),"-j","2"],env=env,
                       stdout=log,stderr=subprocess.STDOUT,check=True)
    archive=builddir/"src/libmedialibrary.a"
    if not archive.is_file() or digest(sdk/"sdk-manifest.json")!=sdk_sha or any(
            digest(p)!=record["vlc_archives"][str(p)] for p in archives):
        raise ValueError("Archive absente ou entrées de build modifiées")
    record["medialibrary_sha256"]=digest(archive)
    (output/"build-proof.json").write_text(json.dumps(record,indent=2)+"\n")
    print("Archive MediaLibrary compilée :",record["medialibrary_sha256"],"; lien consommateur distinct.")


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
