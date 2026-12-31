#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les consommateurs Xiph et SDL2_mixer à leur fermeture attestée."""
import argparse
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
XIPH=runpy.run_path(str(ROOT/"toolchain/verify-xiph-provider.py"))


def run(sdk,mixer,work,provider=None):
    sdk,mixer,work=(p.absolute() for p in (sdk,mixer,work))
    if any(p.resolve()!=p or not p.exists() for p in (sdk,mixer,work)) or work.is_relative_to(sdk):
        raise ValueError("Chemins canoniques hors SDK requis")
    runpy.run_path(str(ROOT/"scripts/disk_guard.py"))["admit_build"](work,1_000_000_000)
    with tempfile.TemporaryDirectory(prefix="xiph-consumer-",dir=work) as temp:
        path=Path(temp)
        trace=path/"trace.cmake"
        trace.write_text("add_link_options(-Wl,-t)\n")
        for mode in ("debug","release"):
            prefix=(provider if provider else sdk.parent/"ps4-kit-xiph/active")/mode
            XIPH["qualify"](prefix,mode,sdk)
            for sample,targets in (("xiph",{"probe":("ogg","vorbis","vorbisenc","vorbisfile","opus","opusfile","FLAC"),
                                            "probe-flacxx":("ogg","FLAC","FLAC++")}),
                                   ("mixer",{"probe":("ogg","vorbis","vorbisfile","opus","opusfile","FLAC")})):
                build=path/(mode+"-"+sample)
                args=["cmake","-G","Ninja","-S",str(ROOT/"samples"/sample),"-B",str(build),
                      "-DCMAKE_TOOLCHAIN_FILE="+str(sdk/"cmake/ps4-kit.cmake"),
                      "-DCMAKE_BUILD_TYPE="+mode.capitalize(),"-DCMAKE_PROJECT_INCLUDE="+str(trace)]
                if provider:
                    args.append("-DXIPH_PROVIDER_PREFIX="+str(prefix))
                if sample=="mixer":
                    args.append("-DSDL_MIXER_ARCHIVE="+str(mixer))
                subprocess.run(args,check=True)
                for target,libs in targets.items():
                    r=subprocess.run(["cmake","--build",str(build),"--target",target,"--parallel","4"],
                                     capture_output=True,text=True)
                    if r.returncode:
                        raise ValueError(r.stdout[-5000:]+r.stderr[-5000:])
                    for lib in libs:
                        family="flac" if lib.startswith("FLAC") else "vorbis" if lib.startswith("vorbis") else lib
                        archive=prefix/family/"lib"/("lib"+lib+".a")
                        hits=[line.split("(",1)[0].strip() for line in r.stdout.splitlines()
                              if "/lib"+lib+".a" in line]
                        if str(archive) not in hits or any(hit!=str(archive) for hit in hits):
                            raise ValueError("Archive Xiph non attestée : "+str(archive)+" "+str(hits[:3]))
                    if "libstdc++" in r.stdout:
                        raise ValueError("Runtime C++ inattendu")
                    subprocess.run(["python3","-B",str(ROOT/"toolchain/check-oelf-dynamic.py"),str(build/target)],check=True)
                subprocess.run(args,check=True,stdout=subprocess.DEVNULL)
                second=subprocess.check_output(["cmake","--build",str(build),"--parallel","4"],text=True)
                if "no work to do" not in second:
                    raise ValueError("Build non incrémental : "+second)
                print("PASS",mode,sample,"ELF, fermeture et cache ; pas de test matériel",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","mixer","workspace"):
        parser.add_argument(name,type=Path)
    parser.add_argument("--provider",type=Path)
    args=parser.parse_args()
    try:
        run(args.sdk,args.mixer,args.workspace,args.provider)
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        parser.exit(1,f"Xiph refusé : {error}\n")
