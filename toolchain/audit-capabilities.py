#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inventaire local des interfaces de compilation. Aucun ELF cible exécuté."""
import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys
import tarfile
import tempfile

HERE = Path(__file__).resolve().parent
PROBES = {
    "AudioOut": "sceAudioOutInit", "Pad": "scePadInit",
    "UserService": "sceUserServiceGetInitialUser",
    "SystemService": "sceSystemServiceParamGetInt",
    "Sysmodule": "sceSysmoduleIsLoaded", "Net": "sceNetSocket",
    "NetCtl": "sceNetCtlGetInfo", "VideoOut": "sceVideoOutOpen",
    "GnmDriver": "sceGnmAreSubmitsAllowed", "libkernel": "sceKernelGetProcessTime",
    "Videodec2": "sceVideodec2Decode",
}


def inventory(archive):
    lock = (HERE / "orbis-runtime.lock").read_text()
    expected = re.search(r"^OPENORBIS_SHA256=([0-9a-f]{64})$", lock, re.M)[1]
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != expected:
            raise ValueError("Empreinte OpenOrbis incorrecte")
        stream.seek(0)
        with tarfile.open(fileobj=stream, mode="r|gz") as src:
            return sorted(m.name.split("/")[-1] for m in src if m.isfile()
                          and re.fullmatch(r"OpenOrbis/PS4Toolchain/lib/[^/]+\.so", m.name))


def compiler_environment(manifest, environment, home, *, resolver=None):
    """Reuse the local SDK compiler selection without contaminating audit JSON."""
    lock = hashlib.sha256((HERE / "orbis-runtime.lock").read_bytes()).hexdigest()
    if manifest.get("runtime_lock_sha256") != lock:
        # A historical SDK may require another compiler. Preserve its explicit
        # environment instead of silently selecting the version of current main.
        print("SDK historique : LLVM de sa révision attendu dans le PATH fourni.",
              file=sys.stderr)
        return dict(environment)
    if resolver is None:
        resolver = runpy.run_path(str(HERE / "sync-sdk.py"))["llvm_environment"]
    with contextlib.redirect_stdout(sys.stderr):
        return resolver(environment, home)


def header_inventory(sdk, recursive=False):
    for directory in ("orbis", "ps4-kit"):
        root = sdk / "include" / directory
        paths = root.rglob("*.h") if recursive else root.glob("*.h")
        for path in sorted(paths):
            yield path.relative_to(sdk / "include").as_posix()


def probe(sdk, temp, lang, header, mode="debug", module=None, *, environment, double_include=False):
    driver = sdk / "bin" / ("ps4-kit-cc" if lang == "c" else "ps4-kit-c++")
    src = temp / ("test." + lang)
    code = ("#include <stddef.h>\n" if module else "") + f"#include <{header}>\n"
    if double_include and not module:
        code += f"#include <{header}>\n"
    args = [("-std=c17" if double_include else "-std=c11") if lang == "c" else "-std=c++20", str(src)]
    elf = temp / "test.elf"
    if module:
        symbol = PROBES[module]
        code += f"__typeof__(&{symbol}) volatile ref = &{symbol};\n"
        code += "int main(void) { return ref == 0; }\n"
        lib = "kernel" if module == "libkernel" else "Sce" + module
        args.extend(["-l" + lib, "-o", str(elf)])
    else:
        args.append("-fsyntax-only")
    src.write_text(code)
    result = subprocess.run([driver, *args], env=dict(environment, PS4_KIT_MODE=mode),
                            capture_output=True, text=True, timeout=30)
    if result.returncode:
        error = next((s for s in result.stderr.splitlines() if "error:" in s), None)
        if not error:
            raise RuntimeError(result.stderr)
        return error.split("error:", 1)[1].strip().replace(str(sdk), "@SDK").replace(str(temp), "@TMP")
    if module:
        imports = subprocess.check_output(["nm", "-u", elf], env=environment, text=True)
        if symbol not in imports.split():
            return "Import absent de l’ELF"
    return "OK"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--recursive-headers", action="store_true",
                        help="include nested types, with each header included twice (C17/C++20)")
    parser.add_argument("--header-mode", choices=("debug", "release"), default="debug",
                        help="SDK mode used for header syntax checks (default Debug)")
    parser.add_argument("--headers-only", action="store_true",
                        help="skip the independent link witnesses")
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    subprocess.run(["python3", "-B", HERE / "verify-orbis-sdk.py", "--output", sdk],
                   check=True, stdout=subprocess.DEVNULL)
    manifest = sdk / "sdk-manifest.json"
    manifest_data = json.loads(manifest.read_text())
    environment = compiler_environment(manifest_data, os.environ, Path.home())
    data = {"kit": manifest_data["kit_commit"],
            "manifest": hashlib.sha256(manifest.read_bytes()).hexdigest(),
            "archive": inventory(args.archive),
            "export": sorted(p.name for p in (sdk / "lib").glob("*.so")),
            "headers": {}, "links": {}}
    with tempfile.TemporaryDirectory() as work:
        temp = Path(work)
        if args.recursive_headers or args.header_mode != "debug" or args.headers_only:
            data["header_checks"] = {
                "scope": "recursive" if args.recursive_headers else "top-level",
                "includes": 2 if args.recursive_headers else 1,
                "mode": args.header_mode, "links_skipped": args.headers_only,
            }
        for name in header_inventory(sdk, args.recursive_headers):
            data["headers"][name] = {
                lang: probe(sdk, temp, lang, name, args.header_mode,
                            environment=environment, double_include=args.recursive_headers)
                for lang in ("c", "cpp")
            }
        for module, symbol in (() if args.headers_only else PROBES.items()):
            header = "ps4-kit/videodec2.h" if module == "Videodec2" else f"orbis/{module}.h"
            data["links"][symbol] = {
                mode + "/" + lang: probe(sdk, temp, lang, header, mode, module, environment=environment)
                for mode in ("debug", "release") for lang in ("c", "cpp")}
    print(json.dumps(data, ensure_ascii=False, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
