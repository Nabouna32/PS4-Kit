#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prepare and verify an isolated, source-locked LLVM 22 runtime for PS4."""
import argparse
import runpy
import hashlib
import json
from pathlib import Path, PurePosixPath
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
LOCK = HERE / "orbis-runtime.lock"
PATCHER = HERE / "patch-orbis-llvm22.py"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def lock_fields():
    return dict(line.split("=", 1) for line in LOCK.read_text().splitlines() if line)


def tree_digest(root):
    if not root.is_dir():
        raise ValueError(f"Missing tree: {root}")
    result = hashlib.sha256()
    for path in sorted(root.rglob("*"), key=lambda p: p.relative_to(root).as_posix()):
        name = path.relative_to(root).as_posix().encode()
        if path.is_symlink():
            value = b"L" + str(path.readlink()).encode()
        elif path.is_file():
            value = b"F" + bytes.fromhex(digest(path))
        elif path.is_dir():
            continue
        else:
            raise ValueError(f"Unexpected tree member: {path}")
        result.update(name + b"\0" + value + b"\0")
    return result.hexdigest()


def extract_headers(archive, base):
    prefix = ("OpenOrbis", "PS4Toolchain", "include")
    count = 0
    with tarfile.open(archive, "r|gz") as source:
        for member in source:
            parts = PurePosixPath(member.name).parts
            if parts[:3] != prefix or len(parts) == 3:
                continue
            if any(part in ("", ".", "..") for part in parts[3:]):
                raise ValueError("Unsafe OpenOrbis header path")
            target = base.joinpath("include", *parts[3:])
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
            elif member.isfile():
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open("xb") as stream:
                    stream.write(source.extractfile(member).read())
                count += 1
            else:
                raise ValueError("Unexpected non-regular OpenOrbis header")
    return count


def source_root(workspace, lock):
    return workspace / "src" / f"llvm-project-{lock['LLVM_VERSION']}.src"


def manifest(workspace, lock):
    base = workspace / "base"
    source = source_root(workspace, lock)
    return {
        "schema_version": 1,
        "lock_sha256": digest(LOCK),
        "patcher_sha256": digest(PATCHER),
        "llvm_archive_sha256": lock["LLVM_SHA256"],
        "openorbis_archive_sha256": lock["OPENORBIS_SHA256"],
        "wchar_bits": int(lock["WCHAR_BITS"]),
        "llvm_source_tree_sha256": tree_digest(source),
        "openorbis_headers_sha256": tree_digest(base),
    }


def prepare(llvm, openorbis, workspace):
    lock = lock_fields()
    for path, key in ((llvm, "LLVM_SHA256"), (openorbis, "OPENORBIS_SHA256")):
        if digest(path) != lock[key]:
            raise ValueError(f"Archive SHA-256 mismatch: {path.name}")
    workspace.mkdir(exist_ok=False)
    (workspace / "src").mkdir()
    prefix = f"llvm-project-{lock['LLVM_VERSION']}.src"
    components = ("runtimes", "libcxx", "libcxxabi", "libunwind", "libc",
                  "cmake", "llvm/cmake", "llvm/utils/lit", "third-party", "LICENSE.TXT")
    # The complete archive identity is checked before invoking tar.
    subprocess.run(["tar", "--no-same-owner", "--no-same-permissions",
                    "-xJf", str(llvm), "-C", str(workspace / "src"),
                    *[f"{prefix}/{name}" for name in components]], check=True)
    count = extract_headers(openorbis, workspace / "base")
    if count != int(lock["OPENORBIS_HEADER_FILES"]):
        raise ValueError(f"Unexpected OpenOrbis header count: {count}")
    subprocess.run(["python3", "-B", str(PATCHER), str(source_root(workspace, lock))],
                   check=True)
    result = manifest(workspace, lock)
    (workspace / "prepared.json").write_text(json.dumps(result, indent=2) + "\n")
    print(f"Prepared {count} headers and verified LLVM source tree")


def verify(workspace):
    recorded = json.loads((workspace / "prepared.json").read_text())
    actual = manifest(workspace, lock_fields())
    if recorded != actual:
        raise ValueError("Prepared source identity changed: use a fresh candidate workspace")
    print("Prepared source identity verified")


def prepare_peak(archive):
    # Taille décompressée complète, même si tar ne prend que certains composants.
    listing = subprocess.check_output(["xz", "--robot", "--list", "--", archive])
    totals, = [line for line in listing.splitlines() if line.startswith(b"totals\t")]
    size = int(totals.split(b"\t")[4])
    if size <= 0:
        raise ValueError("Taille LLVM inconnue")
    return size + 500_000_000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="command", required=True)
    preparation = modes.add_parser("prepare")
    preparation.add_argument("--llvm-archive", type=Path, required=True)
    preparation.add_argument("--openorbis-archive", type=Path, required=True)
    preparation.add_argument("--output", type=Path, required=True)
    verification = modes.add_parser("verify")
    verification.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        if args.command == "prepare":
            admit = runpy.run_path(str(HERE.parent / "scripts/disk_guard.py"))["admit_build"]
            admit(args.output, lambda: prepare_peak(args.llvm_archive))
            prepare(args.llvm_archive.resolve(), args.openorbis_archive.resolve(),
                    args.output.absolute())
        else:
            verify(args.output.resolve())
    except (OSError, ValueError, tarfile.TarError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Runtime preparation failed: {error}\n")


if __name__ == "__main__":
    main()
