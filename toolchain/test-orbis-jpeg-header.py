#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualification de nom de type uniquement : aucun appel ni lien natif JPEG."""
import argparse
import hashlib
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

HERE=Path(__file__).resolve().parent
API=runpy.run_path(str(HERE/"orbis-jpeg-header.py"))


def rejects(call, reason):
    try:
        call()
    except ValueError as exc:
        assert reason in str(exc), exc
    else:
        raise AssertionError(reason)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk",type=Path)
    args=parser.parse_args()
    old,new=API["OLD"],API["NEW"]
    assert API["replace_typo"](b"before "+old+b" after")==b"before "+new+b" after"
    for value in (b"",old+old,new):
        rejects(lambda:API["replace_typo"](value),"Nom")
    rejects(lambda:API["adapt"](b"bad",b"bad"),"Source")
    coverage=(HERE.parent/"docs/evidence/openorbis-0.5.4.tsv").read_text().splitlines()
    assert coverage.count("différent\tinclude/orbis/JpegEnc.h\tinclude/orbis/JpegEnc.h")==1
    print("Transformation JPEG et couverture : PASS")
    if args.sdk is None: return
    sdk=args.sdk.resolve(strict=True)
    raw=(sdk/"include/orbis/JpegEnc.h").read_bytes()
    types=(sdk/"include/orbis/_types/jpeg.h").read_bytes()
    assert hashlib.sha256(types).hexdigest()==API["TYPES_SHA256"]
    if hashlib.sha256(raw).hexdigest()==API["OUTPUT_SHA256"]:
        corrected=raw
    else:
        rejects(lambda:API["adapt"](raw,b"incorrect"),"Types")
        corrected=API["adapt"](raw,types)
        assert corrected.replace(new,old)==raw
    with tempfile.TemporaryDirectory(prefix="jpeg-header-") as temp:
        path=Path(temp)
        inc=path/"include"
        (inc/"orbis/_types").mkdir(parents=True)
        (inc/"orbis/JpegEnc.h").write_bytes(corrected)
        (inc/"orbis/_types/jpeg.h").write_bytes(types)
        if hashlib.sha256(raw).hexdigest()==API["SOURCE_SHA256"]:
            broken=path/"old/orbis"
            (broken/"_types").mkdir(parents=True)
            (broken/"JpegEnc.h").write_bytes(raw)
            (broken/"_types/jpeg.h").write_bytes(types)
            before=path/"before.c"
            before.write_text("#include <orbis/JpegEnc.h>\n")
            failed=subprocess.run([sdk/"bin/ps4-kit-cc","-std=c17","-fsyntax-only","-I"+str(broken.parent),before],capture_output=True,text=True)
            assert failed.returncode!=0 and "OrbisJpgEncOutputInfo" in failed.stderr,failed.stderr
            print("Ancien en-tête : type inconnu confirmé")
        c=path/"probe.c"
        c.write_text("""
#include <orbis/JpegEnc.h>
#include <orbis/JpegEnc.h>
typedef int32_t (*encode_fn)(OrbisJpegEncHandle,const OrbisJpegEncEncodeParam *,OrbisJpegEncOutputInfo *);
_Static_assert(__builtin_types_compatible_p(__typeof__(&sceJpegEncEncode),encode_fn),"type");
""")
        cpp=path/"probe.cpp"
        cpp.write_text("""
#include <orbis/JpegEnc.h>
#include <orbis/JpegEnc.h>
using encode_fn=int32_t (*)(OrbisJpegEncHandle,const OrbisJpegEncEncodeParam *,OrbisJpegEncOutputInfo *);
static_assert(__is_same(decltype(&sceJpegEncEncode),encode_fn));
""")
        major=next(x.split("=",1)[1] for x in (HERE/"orbis-runtime.lock").read_text().splitlines() if x.startswith("LLVM_VERSION=")).split(".")[0]
        for mode in ("host","debug","release"):
            env=dict(os.environ)
            if mode=="host":
                env.pop("PS4_KIT_MODE",None)
                cc,cxx="clang-"+major,"clang++-"+major
            else:
                env["PS4_KIT_MODE"]=mode
                cc,cxx=sdk/"bin/ps4-kit-cc",sdk/"bin/ps4-kit-c++"
            for driver,src,std in ((cc,c,"c17"),(cxx,cpp,"c++20")):
                subprocess.run([driver,"-std="+std,"-Wall","-Wextra","-Werror","-fsyntax-only","-I"+str(inc),src],env=env,check=True)
            print(mode,"C/C++ en-tête autonome PASS")
    print("Aucun appel ni liaison matérielle")

if __name__=="__main__": main()
