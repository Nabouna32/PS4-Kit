#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Construire la charge A13 et associer les unités Annex B aux sorties FFmpeg."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import subprocess

FFMPEG = os.environ.get("FFMPEG", "ffmpeg")
GOP, COUNT, SIZE = 51, 510, 1920 * 1080 * 3 // 2
SOURCE = ("testsrc2=s=1920x1080:r=25,scroll=h=0.007:v=0.003[a];"
          "testsrc2=s=1920x1080:r=25,scroll=h=-0.011:v=-0.005,hflip[b];"
          "[a][b]blend=all_mode=average")
PARAMS = ("threads=1:lookahead-threads=1:asm=0:aud=1:repeat-headers=1:"
          "keyint=51:scenecut=0:bframes=1:b-adapt=0:ref=2:open-gop=0")


def run(*args):
    return subprocess.run([FFMPEG, "-hide_banner", "-nostats", "-xerror", "-y",
                           *args], check=True, stderr=subprocess.PIPE, text=True).stderr


def build(root, keep):
    stream = root / "sequence.h264"
    raw = root / "frames.nv12"
    run("-f", "lavfi", "-i", SOURCE, "-frames:v", str(COUNT), "-c:v", "libx264",
        "-preset", "veryfast", "-profile:v", "main", "-level:v", "4.0",
        "-b:v", "8M", "-maxrate", "12M", "-bufsize", "16M", "-x264-params", PARAMS,
        "-f", "h264", stream)
    data = stream.read_bytes()
    starts = [m.start() for m in re.finditer(b"\x00\x00\x00\x01\x09", data)]
    rate = len(data) * 8 * 25 // COUNT
    print(hashlib.sha256(data).hexdigest(), len(data), rate, "bit/s")
    if hashlib.sha256(data).hexdigest() != "b71a5ae94916139dce067d24735bd26acad9a14e09939209986fe6563afa9b38":
        raise ValueError("Flux A13 différent de la référence")
    if len(starts) != COUNT or starts[0] or not 7000000 <= rate <= 9000000:
        raise ValueError("Nombre d’unités ou débit inattendu")
    log = run("-threads", "1", "-err_detect", "explode", "-i", stream,
              "-vf", "showinfo,format=nv12", "-fps_mode", "passthrough", "-f", "rawvideo", raw)
    frames = re.findall(r"n:\s*(\d+) pts:.*?iskey:(\d) type:([IPB])", log)
    if len(frames) != COUNT or raw.stat().st_size != COUNT * SIZE:
        raise ValueError(log[-800:])
    positions = [None] * COUNT
    hashes = []
    with raw.open("rb") as src:
        for i, (number, key, kind) in enumerate(frames):
            j = i % GOP
            expected = "I" if not j else "B" if j % 2 else "P"
            coded = i if not j else i + (1 if j % 2 else -1)
            # Une tranche par unité, first_mb_in_slice = 0, puis slice_type ue(v).
            unit = data[starts[coded]:starts[coded + 1] if coded + 1 < COUNT else len(data)]
            slices = [nal for nal in unit.split(b"\x00\x00\x01") if nal and nal[0] & 31 in (1, 5)]
            if len(slices) != 1 or not slices[0][1] & 128:
                raise ValueError(f"Tranche invalide {coded}")
            bits = format(slices[0][1], "08b")[1:]
            zeros = bits.index("1")
            slice_type = int(bits[:2 * zeros + 1], 2) - 1
            idr = (slices[0][0] & 31) == 5
            if (int(number), int(key), kind, idr, slice_type) != (
                    i, int(not j), expected, not j, 5 + "PBI".index(expected)):
                raise ValueError((i, number, key, kind, idr, slice_type))
            positions[coded] = i
            hashes.append(hashlib.blake2s(src.read(SIZE)).digest())
    if len(set(hashes)) != COUNT:
        raise ValueError("Sorties identiques")
    if hashlib.sha256(b"".join(hashes)).hexdigest() != "39f377aeb2a90f71c569a28a3f32aaeedc5fe2e26dc277403f9d754b5465d423":
        raise ValueError("Empreintes NV12 différentes de la référence")
    if not keep:
        raw.unlink()
    lengths = [end - start for start, end in zip(starts, starts[1:] + [len(data)])]
    with (root / "sequence.inc").open("w") as out:
        for name, values in (("lengths", lengths), ("positions", positions)):
            out.write(f"static const unsigned {name}[] = {{" + ", ".join(map(str, values)) + "};\n")
        out.write("static const unsigned char expected[][32] = {\n")
        for digest in hashes:
            out.write("    {" + ", ".join(map(str, digest)) + "},\n")
        out.write("};\n")
    print("NV12", hashlib.sha256(b"".join(hashes)).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--keep-raw", action="store_true")
    args = parser.parse_args()
    try:
        build(args.output, args.keep_raw)
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.stderr[-1000:]) from error
