#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Crée des mires originales et un vrai JXL via un encodeur fourni explicitement."""
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import zlib

out = Path(sys.argv[1]).resolve()
cjxl, djxl, ffmpeg = (Path(s).resolve(strict=True) for s in sys.argv[2:])
out.mkdir()
entries = [(256,4,1,2),(257,4,1,2),(258,3,1,8),(259,3,1,1),(262,3,1,1),
           (273,4,1,8+2+9*12+4),(274,3,1,1),(278,4,1,2),(279,4,1,4)]
tiff = b"II" + struct.pack("<HIH", 42, 8, len(entries))
tiff += b"".join(struct.pack("<HHII", *entry) for entry in entries)
tiff += struct.pack("<I", 0) + bytes([0,64,128,255])
(out/"tiny.tiff").write_bytes(tiff)

def chunk(kind, body):
    return struct.pack(">I",len(body))+kind+body+struct.pack(">I",zlib.crc32(kind+body)&0xffffffff)

png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR",struct.pack(">IIBBBBB",2,2,8,0,0,0,0))
png += chunk(b"eXIf",tiff) + chunk(b"zTXt",b"Description\0\0"+zlib.compress(b"PS4 Kit original PNG"))
png += chunk(b"IDAT",zlib.compress(bytes([0,0,64,0,128,255]))) + chunk(b"IEND",b"")
(out/"tiny.png").write_bytes(png)
subprocess.run([str(cjxl),str(out/"tiny.png"),str(out/"tiny.jxl"),"-d","0","--compress_boxes=1","--num_threads=1"],check=True)
jxl=(out/"tiny.jxl").read_bytes()
pos=0
compressed_exif=False
while pos+8<=len(jxl):
    size, kind=struct.unpack_from(">I4s",jxl,pos)
    if size<8 or pos+size>len(jxl):
        raise ValueError("Boîte JXL inattendue")
    if kind==b"brob" and jxl[pos+8:pos+12]==b"Exif":
        compressed_exif=True
    pos+=size
if pos!=len(jxl) or not compressed_exif:
    raise ValueError("Boîte Exif compressée absente")
subprocess.run([str(djxl),str(out/"tiny.jxl"),str(out/"decoded.png"),"--num_threads=1"],check=True)
def pixels(path):
    return subprocess.check_output([str(ffmpeg),"-v","error","-i",str(path),"-f","rawvideo","-pix_fmt","gray","-"])
assert pixels(out/"tiny.png")==pixels(out/"decoded.png")==bytes([0,64,128,255])
for name in ("tiny.tiff","tiny.png","tiny.jxl"):
    print(hashlib.sha256((out/name).read_bytes()).hexdigest(),name)
