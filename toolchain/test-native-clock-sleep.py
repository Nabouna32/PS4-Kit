#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Host contract and isolated target-link check for the replaced libc member."""
import argparse
import hashlib
import os
from pathlib import Path
import runpy
import shlex
import shutil
import subprocess
import tempfile

HERE=Path(__file__).resolve().parent
API=runpy.run_path(str(HERE/"native-clock-sleep.py"))
SOURCE=HERE/"test-native-clock-sleep.c"
PROBE=r"""
#include <time.h>
#include <errno.h>
int main(void) {
    struct timespec now, until, rel={0,1000000};
    if (clock_gettime(CLOCK_MONOTONIC,&now)) return 1;
    if (clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&now,0)) return 2;
    until=now;
    until.tv_nsec+=10000000;
    if(until.tv_nsec>=1000000000) {++until.tv_sec;until.tv_nsec-=1000000000;}
    if (clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&until,0)) return 3;
    if (clock_nanosleep(CLOCK_MONOTONIC,0,&rel,0)) return 4;
    return 0;
}
"""


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def host(root):
    host=root/"host"
    subprocess.run(["cc","-D_POSIX_C_SOURCE=200809L","-std=c11","-Wall","-Wextra","-Werror",
                    SOURCE,"-o",host],check=True)
    subprocess.run([host],check=True,timeout=5)


def target(root,sdk):
    major=(sdk/"llvm-version.txt").read_text().split(".")[0]
    candidate=root/"candidate"
    (candidate/"lib").mkdir(parents=True)
    for name in ("include","libc-overlay"):
        (candidate/name).symlink_to(sdk/name,target_is_directory=True)
    archive=candidate/"lib/libc.a"
    original=sdk/"lib/libc.a"
    sha=digest(original);shutil.copyfile(original,archive)
    ar=f"llvm-ar-{major}"
    def members(path):
        return subprocess.check_output([ar,"t",path],text=True).splitlines()
    before=members(archive)
    record=API["apply"](candidate,major)
    assert members(archive)==[name for name in before if name!=API["MEMBER"]]+["clock-nanosleep-native.o"]
    assert digest(original)==sha
    def hashes(path):
        with tempfile.TemporaryDirectory(dir=root) as work:
            subprocess.run([ar,"x",path],cwd=work,check=True)
            return {p.name:digest(p) for p in Path(work).iterdir() if p.is_file()}
    old,new=hashes(original),hashes(archive)
    assert {k:v for k,v in old.items() if k!=API["MEMBER"]}=={
        k:v for k,v in new.items() if k!="clock-nanosleep-native.o"}
    source=root/"probe.c";source.write_text(PROBE)
    driver=sdk/"bin/ps4-kit-cc"
    for mode in ("debug","release"):
        env=dict(os.environ,PS4_KIT_MODE=mode)
        obj=root/(mode+".o");elf=root/(mode+".elf")
        subprocess.run([driver,"-c",source,"-o",obj],check=True,env=env)
        command=subprocess.run([driver,obj,"-###","-o",elf],check=True,env=env,
                               capture_output=True,text=True)
        args=shlex.split(next(row for row in command.stderr.splitlines() if "ld.lld" in row and "-lc" in row))
        assert args.count("-lc")==1
        args[args.index("-lc")]=str(archive)
        subprocess.run(args,check=True,env=env)
        syms=subprocess.check_output([f"llvm-nm-{major}",elf],text=True)
        assert any(row.split()[-2:]==["W","clock_nanosleep"] for row in syms.splitlines())
        assert any(row.split()[-2:]==["T","__wrap_clock_gettime"] for row in syms.splitlines())
        assert not any(row.split()[-2:]==["U","clock_nanosleep"] for row in syms.splitlines())
        print(mode,"clock_nanosleep corrigé, clock_gettime Kit, exécution cible non réalisée",record["archive_sha256"])


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk",type=Path)
    args=parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="kit-clock-sleep-test-") as directory:
        root=Path(directory);host(root)
        if args.sdk:target(root,args.sdk.resolve(strict=True))
