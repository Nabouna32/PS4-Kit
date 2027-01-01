#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inventaire des déclarations et imports de polices/images ; jamais d'exécution cible."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

HERE=Path(__file__).resolve().parent
MODULES=("Font","FontFt","PngDec","PngEnc","JpegDec","JpegEnc")
DECLARATION=re.compile(r"\b(sce[A-Za-z0-9_]+)\s*\(([^;{}()]*)\)\s*;",re.S)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def declarations(text):
    text=re.sub(r"/\*.*?\*/|//[^\n]*","",text,flags=re.S)
    values={}
    for name,args in DECLARATION.findall(text):
        # Une liste vide n'atteste aucune signature, notamment en C.
        # (void) est distinct et explicite.
        if name in values:
            raise ValueError(f"Déclaration dupliquée : {name}")
        values[name]=not args.strip()
    return values


def exports(text):
    result=set()
    for line in text.splitlines():
        fields=line.split()
        if len(fields)==3 and fields[1] in ("T","W") and re.fullmatch(r"sce[A-Za-z0-9_]+",fields[2]):
            result.add(fields[2])
    return result


def compare(declared, exported):
    return {"declared":sorted(declared),"exports":sorted(exported),
            "missing_declarations":sorted(exported-declared.keys()),
            "missing_exports":sorted(declared.keys()-exported),
            "empty_parameter_lists":sorted(name for name,empty in declared.items() if empty),
            "abi":"NOT_VERIFIED"}


def source(header, names):
    # La seule opération en main() consiste à comparer les adresses.
    # Aucun appel de fonction native, aucune dérivation de signature.
    lines=["#include <"+header+">"]
    for i,name in enumerate(names):
        lines.append(f"__typeof__(&{name}) volatile ref_{i} = &{name};")
    lines.append("int main(void) { unsigned missing = 0;")
    lines.extend(f"missing += ref_{i} == 0;" for i in range(len(names)))
    lines.append("return missing != 0; }")
    return "\n".join(lines)+"\n"


def first_error(stderr,sdk,temp):
    line=next((x for x in stderr.splitlines() if "error:" in x),None)
    if line is None:
        raise RuntimeError(stderr)
    return line.split("error:",1)[1].strip().replace(str(sdk),"@SDK").replace(str(temp),"@TMP")


def probe(sdk, temp, llvm_nm, module, names, mode, lang):
    driver=sdk/"bin"/("ps4-kit-cc" if lang=="c" else "ps4-kit-c++")
    src=temp/("probe."+lang)
    elf=temp/"probe.elf"
    env=dict(os.environ,PS4_KIT_MODE=mode)
    std="-std=c11" if lang=="c" else "-std=c++20"
    header="orbis/"+module+".h"
    src.write_text("#include <"+header+">\n")
    syntax=subprocess.run([driver,std,"-fsyntax-only",src],env=env,capture_output=True,text=True,timeout=60)
    if syntax.returncode:
        return {"syntax":first_error(syntax.stderr,sdk,temp),"link":"NOT_ATTEMPTED_HEADER_INVALID"}
    src.write_text(source(header,names))
    link=subprocess.run([driver,std,src,"-lSce"+module,"-o",elf],env=env,capture_output=True,text=True,timeout=60)
    if link.returncode:
        return {"syntax":"OK","link":first_error(link.stderr,sdk,temp)}
    linked=subprocess.check_output([llvm_nm,"--undefined-only",elf],text=True)
    symbols={line.split()[-1] for line in linked.splitlines() if line.split()}
    missing=set(names)-symbols
    return {"syntax":"OK","link":"OK" if not missing else "IMPORTS_MISSING",
            "imports_missing":sorted(missing),"import_count":len(set(names)&symbols)}


def audit(sdk, llvm_nm):
    sdk=sdk.absolute()
    if sdk.resolve()!=sdk:
        raise ValueError("SDK redirigé")
    subprocess.run(["python3","-B",HERE/"verify-orbis-sdk.py","--output",sdk],
                   check=True,stdout=subprocess.DEVNULL)
    manifest=sdk/"sdk-manifest.json"
    result={"kit":json.loads(manifest.read_text())["kit_commit"],
            "manifest_sha256":digest(manifest),"target_execution":"NOT_PERFORMED","modules":{}}
    with tempfile.TemporaryDirectory() as work:
        temp=Path(work)
        for module in MODULES:
            header=sdk/"include/orbis"/(module+".h")
            stub=sdk/"lib"/("libSce"+module+".so")
            declared=declarations(header.read_text())
            exported=exports(subprocess.check_output([llvm_nm,"--dynamic","--defined-only",stub],text=True))
            if not declared or not exported:
                raise ValueError(f"Inventaire vide : {module}")
            value=compare(declared,exported)
            value["header_sha256"]=digest(header)
            value["import_stub_sha256"]=digest(stub)
            # Lier uniquement les déclarations existantes, même si certaines
            # restent non qualifiées au niveau ABI. Ne pas inventer les autres.
            names=sorted(declared)
            value["probes"]={mode+"/"+lang:probe(sdk,temp,llvm_nm,module,names,mode,lang)
                             for mode in ("debug","release") for lang in ("c","cpp")}
            result["modules"][module]=value
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("--llvm-nm",type=Path,required=True)
    args=parser.parse_args()
    try:
        print(json.dumps(audit(args.sdk,args.llvm_nm),ensure_ascii=False,indent=2,sort_keys=True))
    except (OSError,ValueError,TypeError,KeyError,subprocess.CalledProcessError) as error:
        parser.exit(1,f"Audit imports images/polices : {error}\n")


if __name__=="__main__":
    main()
