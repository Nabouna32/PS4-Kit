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


# This is intentionally a lexical inventory, not a C/C++ parser or ABI
# inference. The historical source has thousands of identical one-line
# declarations; explicit (void), arguments, macros and other return types
# are outside this metric. Preserve line numbers when excluding comments.
IGNORED_TEXT = re.compile(r'/\*.*?\*/|//(?:\\\r?\n|[^\n])*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
EMPTY_VOID = re.compile(r"^[ \t]*(?:extern[ \t]+)?void[ \t]+([A-Za-z_][A-Za-z0-9_]*)[ \t]*\([ \t]*\)[ \t]*;[ \t]*$")


def empty_void_declarations(text):
    clean = IGNORED_TEXT.sub(lambda match: "".join("\n" if c == "\n" else " " for c in match[0]), text)
    continuation = False
    result = []
    for line, value in enumerate(clean.splitlines(), 1):
        directive = continuation or value.lstrip().startswith("#")
        continuation = directive and value.rstrip().endswith("\\")
        if not directive and (match := EMPTY_VOID.fullmatch(value)):
            result.append((line, match[1]))
    return result


def import_symbol_index(output, paths):
    allowed = {str(path): path.name for path in paths}
    names = {}
    for line in output.splitlines():
        if not line.strip():
            continue
        file, separator, fields = line.rpartition(": ")
        if not separator or file not in allowed:
            raise ValueError(f"Sortie llvm-nm inattendue : {line}")
        parts = fields.split()
        if len(parts) < 2:
            raise ValueError(f"Symbole llvm-nm illisible : {line}")
        names.setdefault(parts[0], set()).add(allowed[file])
    return names


def prototype_inventory(sdk, environment):
    paths = sorted((sdk / "lib").glob("*.so"))
    if not paths:
        raise ValueError("Aucune bibliothèque d’import dans le SDK")
    # Match names in existing link stubs only. No calling convention,
    # return value, argument or runtime accessibility is inferred.
    output = subprocess.check_output(
        ["llvm-nm", "-D", "--defined-only", "--format=posix", "--print-file-name",
         *(str(path) for path in paths)], env=environment, text=True, timeout=60)
    exports = import_symbol_index(output, paths)
    headers = {}
    unique = set()
    for name in header_inventory(sdk, True):
        # The public Kit APIs have independent typed contracts; keep their
        # inventory separate from inherited OpenOrbis candidates.
        if not name.startswith("orbis/"):
            continue
        declarations = empty_void_declarations((sdk / "include" / name).read_text())
        if declarations:
            headers[name] = [{"line": line, "name": symbol} for line, symbol in declarations]
            unique.update(symbol for _, symbol in declarations)
    matches = {symbol: sorted(exports.get(symbol, ())) for symbol in sorted(unique)}
    return {
        "scope": "orbis recursive, lexical empty-void declaration candidates",
        "headers": headers,
        "imports_by_name": matches,
        "summary": {
            "headers_with_candidates": len(headers),
            "declarations": sum(len(rows) for rows in headers.values()),
            "unique_names": len(unique),
            "matched_names": sum(bool(files) for files in matches.values()),
            "unmatched_names": sum(not files for files in matches.values()),
            "multiple_import_libraries": sum(len(files) > 1 for files in matches.values()),
            "import_libraries_examined": len(paths),
        },
        "limitation": "No verified ABI or execution: () is not necessarily a missing argument list in C++, and a name match is not a callable interface.",
    }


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
    parser.add_argument("--prototypes-only", action="store_true",
                        help="report historical empty void declarations and link-stub names without compiling")
    args = parser.parse_args()
    if args.prototypes_only and (args.recursive_headers or args.header_mode != "debug" or args.headers_only):
        parser.error("--prototypes-only is independent of syntax/link options")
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
    if args.prototypes_only:
        data["prototype_inventory"]=prototype_inventory(sdk, environment)
        print(json.dumps(data, ensure_ascii=False, indent=2, sort_keys=True))
        return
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
