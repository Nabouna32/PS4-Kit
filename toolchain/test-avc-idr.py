#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Générer une IDR AVC Annex B et contrôler une image NV12 compacte."""
import argparse
import hashlib
from pathlib import Path
import subprocess

WIDTH, HEIGHT = 320, 240
AVC_SHA256 = "f1c8721ff01193d9eb3f3c6ae4cb22a0e74834c667c714f617096d63b1fa6cca"


def ue(value):
    """Code exponentiel de Golomb non signé."""
    bits = bin(value + 1)[2:]
    return "0" * (len(bits) - 1) + bits


def pack(bits):
    return int(align(bits), 2).to_bytes((len(bits) + 7) // 8, "big")


def align(bits):
    return bits + "0" * (-len(bits) % 8)


def nal(header, payload):
    data = bytearray(b"\x00\x00\x00\x01")
    data.append(header)
    zeros = 0
    for byte in payload:
        if zeros == 2 and byte <= 3:
            data.append(3)
            zeros = 0
        data.append(byte)
        zeros = zeros + 1 if byte == 0 else 0
    return data


def stream():
    # Baseline niveau 3.0, POC type 2, une référence, image progressive.
    sps = ue(0) + ue(0) + ue(2) + ue(1) + "0"
    sps += ue(WIDTH // 16 - 1) + ue(HEIGHT // 16 - 1) + "1100"
    # PPS 0, CAVLC, sans pondération, contrôle du filtre de blocs.
    pps = "1100" + ue(0) * 3 + "000" + ue(0) * 3 + "100"
    # Tranche I, frame_num et idr_pic_id nuls, filtre désactivé.
    bits = ue(0) + ue(2) + ue(0) + "0000" + ue(0) + "00" + ue(0) + ue(1)
    payload = bytearray()
    for row in range(HEIGHT // 16):
        for col in range(WIDTH // 16):
            payload.extend(pack(bits + ue(25)))  # I_PCM
            bits = ""
            payload.extend(bytes([32 + 8 * col + row]) * 256)
            payload.extend(bytes([64 + row]) * 64)
            payload.extend(bytes([192 - col]) * 64)
    payload.append(0x80)
    return (nal(0x67, bytes([66, 0xC0, 30]) + pack(sps + "1"))
            + nal(0x68, pack(pps + "1")) + nal(0x65, payload))


def verify(frame):
    size = WIDTH * HEIGHT
    if len(frame) != size * 3 // 2:
        raise ValueError(f"Taille NV12 incorrecte ({len(frame)} octets)")
    # Référence en ordre de balayage, indépendante du découpage de la tranche.
    y = bytes(32 + x // 16 * 8 + r // 16 for r in range(HEIGHT) for x in range(WIDTH))
    uv = bytes(v for r in range(HEIGHT // 2) for x in range(WIDTH // 2)
               for v in (64 + r // 8, 192 - x // 8))
    for name, actual, expected in (("Y", frame[:size], y), ("UV", frame[size:], uv)):
        if actual != expected:
            index = next(i for i, v in enumerate(actual) if v != expected[i])
            raise ValueError(f"Plan {name}, octet {index} obtenu {actual[index]}, attendu {expected[index]}")
        print(name, hashlib.sha256(actual).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--emit", type=Path, help="créer un fichier AVC sans écraser un fichier existant")
    mode.add_argument("--check", type=Path, help="contrôler une image NV12 de 320 × 240")
    args = parser.parse_args()
    if args.check:
        verify(args.check.read_bytes())
        return
    data = stream()
    if hashlib.sha256(data).hexdigest() != AVC_SHA256:
        raise ValueError("Le flux AVC diffère du témoin qualifié")
    print("AVC", AVC_SHA256)
    if args.emit:
        with args.emit.open("xb") as output:
            output.write(data)
        return
    result = subprocess.run(
        ["ffmpeg", "-v", "error", "-xerror", "-f", "h264", "-i", "pipe:0",
         "-pix_fmt", "nv12", "-f", "rawvideo", "pipe:1"],
        input=data, stdout=subprocess.PIPE, check=True, timeout=15)
    verify(result.stdout)


if __name__ == "__main__":
    main()
