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


def stream(index=0, sequence=False):
    # Main, niveau 3.0, POC type 0 sur quatre bits, deux références.
    sps = ue(0) * 4 + ue(2) + "0"
    sps += ue(WIDTH // 16 - 1) + ue(HEIGHT // 16 - 1) + "1100"
    pps = "1100" + ue(0) * 3 + "000" + ue(0) * 3 + "100"
    # IDR puis trois couples P-B. Les B ne sont pas des références.
    position = (0, 2, 1, 4, 3, 6, 5)[index]
    frame_num = 0 if not index else 1 + index // 2
    kind = 2 if not index else 1 - index % 2
    bits = ue(0) + ue(kind) + ue(0) + format(frame_num, "04b")
    bits += (ue(0) if not index else "") + format(2 * position, "04b")
    if kind == 1:
        # B_Bi_16x16, deux vecteurs nuls, aucun résidu. Moyenne des deux références.
        bits += "1000" + ue(0) + ue(1)
        block = ue(0) + ue(3) + ue(0) * 5
        return nal(0x01, pack(bits + block * 300 + "1"))
    if kind == 0:
        bits += "000" + ue(0) + ue(1)
        payload = pack(bits + ue(0) + ue(30))
        payload += bytes([32 + 8 * position]) * 256 + bytes([64]) * 64 + bytes([192]) * 64
        return nal(0x61, payload + pack(ue(299) + "1"))
    bits += "00" + ue(0) + ue(1)
    if not sequence:
        sps = ue(0) + ue(0) + ue(2) + ue(1) + "0" + ue(19) + ue(14) + "1100"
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
    return (nal(0x67, bytes([77, 0, 30] if sequence else [66, 0xC0, 30]) + pack(sps + "1"))
            + nal(0x68, pack(pps + "1")) + nal(0x65, payload))


def verify(frame, index=0):
    size = WIDTH * HEIGHT
    if len(frame) != size * 3 // 2:
        raise ValueError(f"Taille NV12 incorrecte ({len(frame)} octets)")
    # Référence en ordre de balayage, indépendante du découpage de la tranche.
    y = bytes(32 + 8 * (x // 16) + r // 16 +
              (8 * index if r < 16 and x < 16 else 0)
              for r in range(HEIGHT) for x in range(WIDTH))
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
    parser.add_argument("--sequence", action="store_true", help="sept images successives")
    args = parser.parse_args()
    if args.sequence and args.check:
        parser.error("--check accepte une seule image")
    if args.check:
        verify(args.check.read_bytes())
        return
    units = [stream(i, args.sequence) for i in range(7 if args.sequence else 1)]
    data = b"".join(units)
    if not args.sequence and hashlib.sha256(units[0]).hexdigest() != AVC_SHA256:
        raise ValueError("Le flux AVC diffère du témoin qualifié")
    if args.sequence and hashlib.sha256(data).hexdigest() != "b30a02e0c5c1cde3bbc4f6c5ff2e596a4d548b9f110b85163f2979336a2ea91d":
        raise ValueError("La séquence AVC diffère du témoin qualifié")
    print("AVC", hashlib.sha256(data).hexdigest())
    if args.emit:
        with args.emit.open("xb") as output:
            output.write(data)
        if args.sequence:
            with args.emit.with_suffix(".inc").open("x") as header:
                header.write("static const unsigned lengths[] = {" +
                             ", ".join(str(len(unit)) for unit in units) + "};\n")
        return
    result = subprocess.run(
        ["ffmpeg", "-v", "error", "-xerror", "-f", "h264", "-i", "pipe:0",
         "-pix_fmt", "nv12", "-f", "rawvideo", "pipe:1"],
        input=data, stdout=subprocess.PIPE, check=True, timeout=15)
    size = WIDTH * HEIGHT * 3 // 2
    if len(result.stdout) != len(units) * size:
        raise ValueError("Nombre ou taille des images incorrect")
    for i in range(len(units)):
        verify(result.stdout[i * size:(i + 1) * size], i)


if __name__ == "__main__":
    main()
