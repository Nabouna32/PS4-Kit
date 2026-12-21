#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
out=$1
shift
python3 -B "$(dirname "$0")/../../toolchain/test-avc-a11.py" "$out" "$@"
xxd -i -n idr "$out/sequence.h264" | sed 's/^unsigned char/static const unsigned char/; /unsigned int idr_len/d' > "$out/idr.inc"
