#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 FIXTURE_DIR FFMPEG" >&2; exit 2; }
out=$(realpath -e "$1") ffmpeg=$(realpath -e "$2")
printf '%s  %s\n' e7e7fb30477f717e6f55f9180a70386c62677ef8a4d4d1a5d948f4098aa3eb99 "$ffmpeg" | sha256sum -c -
cd "$out"
common=(-v error -f lavfi -i testsrc2=size=64x48:rate=3:duration=1 -frames:v 3 -an)
exact=(-threads 1 -fflags +bitexact -flags:v +bitexact -n)
"$ffmpeg" "${common[@]}" -pix_fmt yuv420p -c:v libx264 -preset ultrafast -crf 18 -movflags +faststart "${exact[@]}" h264.mp4
"$ffmpeg" "${common[@]}" -pix_fmt yuv420p -c:v libvpx-vp9 -deadline good -cpu-used 4 -row-mt 0 -crf 25 -b:v 0 "${exact[@]}" vp9.webm
"$ffmpeg" "${common[@]}" -c:v mpeg4 "${exact[@]}" mpeg4.avi
"$ffmpeg" "${common[@]}" -c:v wmv2 "${exact[@]}" wmv2.asf
# Flux audio silencieux original pour qualifier la distinction audio/vidéo.
"$ffmpeg" -v error -f lavfi -i testsrc2=size=64x48:rate=3:duration=1 \
  -f lavfi -i anullsrc=r=48000:cl=mono -t 1 -c:v wmv2 -c:a wmav2 -b:a 64k \
  -threads 1 -fflags +bitexact -flags:v +bitexact -flags:a +bitexact -n wmv2-wmav2.asf
sha256sum -c - <<'HASH'
44764c1ff6bf6e31faee5f8afd4f87c1f674784ee51e1e307cae58287918324e  h264.mp4
0bbde3111d707feb185ac489277cae9c614d4ae0ac70f862de870202866fd0fa  vp9.webm
48bb36beff38de3fc684c0285490532ada3815b7ca6074f393e4fe7ca763cd0d  mpeg4.avi
2e3229a3aa7fe82413ffeba0a606006a6974992236e47f830aa7da41e8e8b44b  wmv2.asf
65c86f6f7320578d95b23136cda8aeb4ab0772384dc6377106a16acf395a579f  wmv2-wmav2.asf
HASH
