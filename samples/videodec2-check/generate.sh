#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
out=$1
shift
if [[ -v VD2_REFERENCE ]]; then
    # Réutilisation explicite des deux entrées A13, jamais du code compilé.
    [[ -n $VD2_REFERENCE && $VD2_REFERENCE == /* ]] || exit 2
    cp -- "$VD2_REFERENCE"/sequence.{h264,inc} "$out/"
    (cd "$out" && sha256sum -c - <<'SUM'
b71a5ae94916139dce067d24735bd26acad9a14e09939209986fe6563afa9b38  sequence.h264
7b79b8af24b86075383204d5d312085a400d8ed687cd9b76846d9b451e326ee0  sequence.inc
SUM
    )
    if [[ $# == 1 && $1 == --keep-raw ]]; then
        "${FFMPEG:-ffmpeg}" -v error -xerror -i "$out/sequence.h264" -pix_fmt nv12 -f rawvideo "$out/frames.nv12"
    elif (( $# )); then exit 2; fi
else
    python3 -B "$(dirname "$0")/../../toolchain/test-avc-a13.py" "$out" "$@"
fi
xxd -i -n idr "$out/sequence.h264" | sed 's/^unsigned char/static const unsigned char/; /unsigned int idr_len/d' > "$out/idr.inc"
