#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualification d'inclusion uniquement ; ne lie ni n'appelle aucun périphérique."""
import argparse
import hashlib
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
API = runpy.run_path(str(HERE / "orbis-usbd-header.py"))


def rejects(call, reason):
    try:
        call()
    except ValueError as exc:
        assert reason in str(exc), exc
    else:
        raise AssertionError(reason)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, help="SDK avec copie OpenOrbis exacte")
    args = parser.parse_args()
    old, new = API["OLD"], API["NEW"]
    assert API["replace_include"](b"before\n"+old+b"\nafter") == b"before\n"+new+b"\nafter"
    for data in (b"", old+b"\n"+old, new):
        rejects(lambda: API["replace_include"](data), "Inclusion")
    rejects(lambda: API["adapt"](b"incorrect", b"incorrect"), "Source")
    coverage = (HERE.parent / "docs/evidence/openorbis-0.5.4.tsv").read_text().splitlines()
    assert coverage.count("différent\tinclude/orbis/Usbd.h\tinclude/orbis/Usbd.h") == 1
    print("Transformation Usbd, quatre refus et couverture export : PASS")
    if args.sdk is None:
        return
    sdk = args.sdk.resolve(strict=True)
    source = sdk / "include/orbis/Usbd.h"
    types = sdk / "include/orbis/_types/libusb.h"
    if hashlib.sha256(source.read_bytes()).hexdigest() == API["OUTPUT_SHA256"]:
        content = source.read_bytes()
        assert hashlib.sha256(types.read_bytes()).hexdigest() == API["TYPES_SHA256"]
    else:
        rejects(lambda: API["adapt"](source.read_bytes(), b"incorrect"), "Types")
        content = API["adapt"](source.read_bytes(), types.read_bytes())
        assert content.replace(new, old) == source.read_bytes()
    with tempfile.TemporaryDirectory(prefix="usbd-headers-") as temp:
        path = Path(temp)
        inc = path / "include"
        (inc / "orbis/_types").mkdir(parents=True)
        (inc / "orbis/Usbd.h").write_bytes(content)
        (inc / "orbis/_types/libusb.h").write_bytes(types.read_bytes())
        if hashlib.sha256(source.read_bytes()).hexdigest() == API["SOURCE_SHA256"]:
            old_include = path / "old/orbis"
            old_include.mkdir(parents=True)
            (old_include / "Usbd.h").write_bytes(source.read_bytes())
            before = path / "before.c"
            before.write_text("#include <orbis/Usbd.h>\n")
            failed = subprocess.run([sdk/"bin/ps4-kit-cc", "-std=c17", "-fsyntax-only",
                                     "-I"+str(old_include.parent), before],
                                    capture_output=True, text=True)
            assert failed.returncode != 0 and "libusb.h" in failed.stderr, failed.stderr
            print("Ancien en-tête : inclusion libusb.h absente confirmée")
        # Vérifier les déclarations à travers des types, jamais un appel SceUsbd.
        c = path / "probe.c"
        c.write_text("""
#include <orbis/Usbd.h>
#include <orbis/Usbd.h>
typedef int32_t (*list_fn)(libusb_device ***);
typedef struct libusb_control_setup *(*setup_fn)(struct libusb_transfer *);
_Static_assert(__builtin_types_compatible_p(__typeof__(&sceUsbdGetDeviceList), list_fn), "list");
_Static_assert(__builtin_types_compatible_p(__typeof__(&sceUsbdControlTransferGetSetup), setup_fn), "setup");
""")
        cpp = path / "probe.cpp"
        cpp.write_text("""
#include <orbis/Usbd.h>
#include <orbis/Usbd.h>
using list_fn = int32_t (*)(libusb_device ***);
using setup_fn = libusb_control_setup *(*)(libusb_transfer *);
static_assert(__is_same(decltype(&sceUsbdGetDeviceList), list_fn));
static_assert(__is_same(decltype(&sceUsbdControlTransferGetSetup), setup_fn));
""")
        version = next(x.split("=",1)[1] for x in (HERE/"orbis-runtime.lock").read_text().splitlines() if x.startswith("LLVM_VERSION=")).split(".")[0]
        for mode in ("host", "debug", "release"):
            env = dict(os.environ)
            if mode == "host":
                env.pop("PS4_KIT_MODE", None)
                cc, cxx = "clang-"+version, "clang++-"+version
            else:
                env["PS4_KIT_MODE"] = mode
                cc, cxx = sdk/"bin/ps4-kit-cc", sdk/"bin/ps4-kit-c++"
            for driver, src, standard in ((cc,c,"c17"), (cxx,cpp,"c++20")):
                subprocess.run([driver,"-std="+standard,"-Wall","-Wextra","-Werror",
                                "-fsyntax-only","-I"+str(inc),src], env=env, check=True)
            print(mode, "C/C++ en-tête autonome PASS")
    print("Aucun lien ni appel matériel")


if __name__ == "__main__":
    main()
