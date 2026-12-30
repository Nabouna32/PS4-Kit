#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier qrcodegen statique et les matrices de référence originales."""
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import sys
import tarfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "toolchain"
QUALIFY = runpy.run_path(str(TOOLS / "qualify-static-provider.py"))["qualify"]


def reference(archive):
    lock = json.loads((TOOLS / "qrcodegen.lock.json").read_text())
    if hashlib.sha256(archive.read_bytes()).hexdigest() != lock["sha256"]:
        raise ValueError("Archive source inattendue")
    name = "python/qrcodegen.py"
    record = lock["files"][name]
    with tarfile.open(archive) as source:
        member = source.getmember("QR-Code-generator-" + lock["commit"] + "/" + name)
        if not member.isfile():
            raise ValueError("Référence Python non régulière")
        data = source.extractfile(member).read()
    if (hashlib.sha256(data).hexdigest() != record["sha256"] or
            hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest() != record["blob"]):
        raise ValueError("Référence Python différente du tag officiel")
    namespace = {"__name__": "qrcodegen_reference"}
    exec(compile(data, name, "exec"), namespace)
    qr, segment = namespace["QrCode"], namespace["QrSegment"]
    vectors = [
        (segment.make_segments("PS4-KIT"), qr.Ecc.LOW, 1, 1, 0, 21, 0xc90e8452f747081b),
        (segment.make_segments("https://example.invalid/ps4"), qr.Ecc.QUARTILE, 1, 40, -1, 29, 0x350f2e1bead11857),
        ([segment.make_bytes(bytes([0,1,2,127,128,255]))], qr.Ecc.HIGH, 2, 2, 3, 25, 0x1ab6b6950fe7c893),
        (segment.make_segments("1234567890"*50), qr.Ecc.MEDIUM, 1, 40, -1, 57, 0x8902e0f00a80779f),
        ([segment.make_bytes(bytes(i % 256 for i in range(2953)))], qr.Ecc.LOW, 40, 40, 0, 177, 0x5751dec38ff33a59),
    ]
    for segments, ecc, minimum, maximum, mask, size, expected in vectors:
        matrix = qr.encode_segments(segments, ecc, minimum, maximum, mask, False)
        value = 14695981039346656037
        if matrix.get_size() != size:
            raise ValueError("Dimension de référence différente")
        for y in range(size):
            for x in range(size):
                value = ((value ^ int(matrix.get_module(x,y))) * 1099511628211) & ((1<<64)-1)
        if value != expected:
            raise ValueError("Matrice de référence différente")
    print("Référence Python officielle : 5 matrices synthétiques exactes", flush=True)


def inspect(mode, prefix, consumer):
    lock = (TOOLS / "orbis-runtime.lock").read_text().splitlines()
    major = next(line.split("=", 1)[1] for line in lock if line.startswith("LLVM_VERSION=")).split(".")[0]
    undefined = subprocess.check_output([f"llvm-nm-{major}", "-u", str(prefix / "lib/libqrcodegen.a")], text=True)
    symbols = {line.split()[-1] for line in undefined.splitlines() if line.split()}
    if symbols & {"malloc", "calloc", "realloc", "free"}:
        raise ValueError("Allocation dynamique inattendue dans le fournisseur C")
    for name in ("c-test", "cxx-test"):
        binary = consumer / name
        defined = subprocess.check_output([f"llvm-nm-{major}", "--defined-only", str(binary)], text=True)
        for symbol in ("qrcodegen_encodeText", "qrcodegen_encodeBinary", "qrcodegen_getModule"):
            if not any(line.endswith(" " + symbol) for line in defined.splitlines()):
                raise ValueError(f"Symbole lié absent : {symbol}")
        if mode != "host":
            subprocess.run(["python3", "-B", str(TOOLS / "check-oelf-dynamic.py"), str(binary)], check=True)
    print(f"{mode}: archive C sans allocation dynamique et symboles consommateurs vérifiés")


if __name__ == "__main__":
    if len(sys.argv) == 4:
        reference(Path(sys.argv[2]))
    QUALIFY("qrcodegen", {"test.c":"test-qrcodegen.c", "test.cpp":"test-qrcodegen.c"},
            """cmake_minimum_required(VERSION 3.24)
project(qrcodegen_check LANGUAGES C CXX)
find_package(qrcodegen 1.8.0 EXACT CONFIG REQUIRED)
add_executable(c-test test.c)
add_executable(cxx-test test.cpp)
target_compile_options(c-test PRIVATE -UNDEBUG)
target_compile_options(cxx-test PRIVATE -UNDEBUG)
target_link_libraries(c-test PRIVATE qrcodegen::qrcodegen)
target_link_libraries(cxx-test PRIVATE qrcodegen::qrcodegen)
""", "qrcodegen", ["-lqrcodegen"], inspect=inspect)
