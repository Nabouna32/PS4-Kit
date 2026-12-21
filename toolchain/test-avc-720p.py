#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Flux progressif Main 720p, une IDR puis 150 paires P-B sans réinitialisation."""
import argparse
import hashlib
from pathlib import Path
import runpy
import subprocess
import tempfile

avc = runpy.run_path(str(Path(__file__).with_name("test-avc-idr.py")))
ue, pack, nal = (avc[name] for name in ("ue", "pack", "nal"))
WIDTH, HEIGHT, COUNT = 1280, 720, 301
DIGEST = "7f77251e1d0d3df2407cbb63370ba19e757233814ab241add5005bdee7338328"


def unit(i):
    # frame_num et POC sur douze bits, sans rebouclage.
    position = 0 if i == 0 else i + 1 if i % 2 else i - 1
    kind = 2 if not i else 1 - i % 2
    frame = 0 if not i else 1 + i // 2
    bits = ue(0) + ue(kind) + ue(0) + format(frame, "012b")
    bits += (ue(0) if not i else "") + format(2 * position, "012b")
    if kind == 1:
        # B_Skip avec prédiction spatiale directe et vecteurs nuls.
        return nal(0x01, pack(bits + "1000" + ue(0) + ue(1) + ue(3600) + "1"))
    if kind == 0:
        bits += "000" + ue(0) + ue(1)
        payload = pack(bits + ue(0) + ue(30))
        payload += bytes([32 + position % 192]) * 256 + bytes([64]) * 64 + bytes([192]) * 64
        return nal(0x61, payload + pack(ue(3599) + "1"))
    sps = ue(0) + ue(8) + ue(0) + ue(8) + ue(2) + "0" + ue(79) + ue(44) + "1100"
    pps = "1100" + ue(0) * 3 + "000" + ue(0) * 3 + "100"
    bits += "00" + ue(0) + ue(1)
    payload = bytearray()
    for row in range(45):
        for col in range(80):
            payload.extend(pack(bits + ue(25)))
            bits = ""
            payload.extend(bytes([32 + 2 * col + row]) * 256)
            payload.extend(bytes([64 + row]) * 64)
            payload.extend(bytes([192 - col]) * 64)
    payload.append(0x80)
    return (nal(0x67, bytes([77, 0, 31]) + pack(sps + "1"))
            + nal(0x68, pack(pps + "1")) + nal(0x65, payload))


def verify(data):
    reference = bytearray(32 + 2 * (x // 16) + y // 16
                          for y in range(HEIGHT) for x in range(WIDTH))
    reference.extend(v for y in range(HEIGHT // 2) for x in range(WIDTH // 2)
                     for v in (64 + y // 8, 192 - x // 8))
    # Fichier temporaire anonyme pour ne pas accumuler les 416 Mo décodés en mémoire.
    with tempfile.TemporaryFile() as output:
        subprocess.run(["ffmpeg", "-v", "error", "-xerror", "-f", "h264", "-i", "pipe:0",
                        "-fps_mode", "passthrough", "-pix_fmt", "nv12", "-f", "rawvideo", "pipe:1"],
                       input=data, stdout=output, check=True, timeout=60)
        output.seek(0)
        for i in range(COUNT):
            left = (i & ~1) % 192
            right = ((i + 1) & ~1) % 192
            for y in range(16):
                reference[y * WIDTH:y * WIDTH + 16] = bytes([32 + (left + right) // 2]) * 16
            actual = output.read(len(reference))
            if actual != reference:
                offset = next((k for k, (a, b) in enumerate(zip(actual, reference)) if a != b), len(actual))
                raise ValueError(f"Image {i}, premier écart NV12 à {offset}")
        if output.read(1):
            raise ValueError("Sortie supplémentaire")
    print(f"{COUNT} images NV12 conformes, {COUNT * len(reference)} octets")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emit", type=Path)
    args = parser.parse_args()
    units = [unit(i) for i in range(COUNT)]
    data = b"".join(units)
    digest = hashlib.sha256(data).hexdigest()
    print("AVC", digest, len(data))
    if digest != DIGEST:
        raise ValueError("Empreinte AVC 720p incorrecte")
    if args.emit:
        with args.emit.open("xb") as stream:
            stream.write(data)
        with args.emit.with_suffix(".inc").open("x") as header:
            header.write("static const unsigned lengths[] = {" +
                         ", ".join(str(len(item)) for item in units) + "};\n")
    else:
        verify(data)


if __name__ == "__main__":
    main()
