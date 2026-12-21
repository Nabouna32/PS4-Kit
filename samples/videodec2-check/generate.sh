#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
python3 -B "$(dirname "$0")/../../toolchain/test-avc-idr.py" --sequence --emit "$1/sequence.h264"
xxd -i -n idr "$1/sequence.h264" | sed 's/^unsigned char/static const unsigned char/; /unsigned int idr_len/d' > "$1/idr.inc"
