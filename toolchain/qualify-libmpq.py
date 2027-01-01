#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Construire et tester les profils libmpq ; livrer un candidat D/R hors SDK."""
from pathlib import Path
import os
import runpy
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent


def main():
    if len(sys.argv)!=4:
        raise SystemExit("Usage : qualify-libmpq.py SDK SOURCE SORTIE")
    sdk,archive,out=runpy.run_path(str(HERE/"qualify-static-provider.py"))["validate_paths"](
        *(Path(arg) for arg in sys.argv[1:]))
    with tempfile.TemporaryDirectory(prefix="libmpq-port-",dir=out.parent) as temp:
        work=Path(temp)
        candidate=work/"candidate"
        candidate.mkdir()
        for mode in ("host","debug","release"):
            stage=work/mode
            checked=work/(mode+"-consumer")
            subprocess.run([sys.executable,"-B",str(HERE/"build-libmpq.py"),mode,str(sdk),str(archive),str(stage)],check=True)
            subprocess.run([sys.executable,"-B",str(HERE/"verify-libmpq-consumer.py"),str(sdk),mode,str(stage),str(checked)],check=True)
            if mode!="host":
                os.rename(checked/"relocated",candidate/mode)
        if out.exists() or out.is_symlink():
            raise ValueError("Sortie apparue pendant le build")
        os.rename(candidate,out)
    print("Candidat D/R vérifié hors console :",out)


if __name__=="__main__":
    main()
