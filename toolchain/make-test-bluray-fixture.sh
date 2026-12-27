#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 FFMPEG TSMUXER GENISOIMAGE OUTPUT" >&2; exit 2; }
ffmpeg=$1 muxer=$2 generator=$3 out=$4
printf '%s  %s\n' e7e7fb30477f717e6f55f9180a70386c62677ef8a4d4d1a5d948f4098aa3eb99 "$ffmpeg" \
    7c20d86925f540f88bc308f626780692f3b477d4bdae9510ced13f40438ffdc5 "$muxer" \
    ef459d88c503ca745412d3093a1aa1a670c3258dff65b2c2b1ab9a6d3d77b5a9 "$generator" | sha256sum -c -
cd "$out"
"$ffmpeg" -v error -f lavfi -i testsrc2=size=1280x720:rate=24:duration=1 -frames:v 24 -pix_fmt yuv420p \
    -c:v libx264 -preset ultrafast -profile:v high -level:v 4.1 -crf 26 -threads 1 \
    -x264-params bluray-compat=1:keyint=24:min-keyint=24:scenecut=0 -n synthetic-bd.mp4
printf '%s\n' 'MUXOPT --blu-ray' 'V_MPEG4/ISO/AVC, "synthetic-bd.mp4", track=1' > synthetic.meta
"$muxer" synthetic.meta disc > mux.log
printf '%s  %s\n' 2a1ee1df5667a41b66171c118247d1a68cd90af12e14985e57ce43d49b8af0ba synthetic-bd.mp4 \
    f843a85ae58a74ca476cef0f2ab21919d46bcac34ad2bee2d046faa96239ed87 disc/BDMV/PLAYLIST/00000.mpls \
    c76f6fc6f8c817b54724e3a8f10e7add3480c568abaf0f6ae49a556b59900351 disc/BDMV/STREAM/00000.m2ts | sha256sum -c -
mkdir -p disc/BDMV/META/DL
printf '%s\n' '<disclib><title><name>PS4 Kit synthetic disc</name></title></disclib>' > disc/BDMV/META/DL/bdmt_eng.xml
"$generator" -quiet -udf -V KIT_BD_SYNTH -o disc.iso disc
find disc -type f -print0 | sort -z | xargs -0 sha256sum > image.sha256
sha256sum disc.iso >> image.sha256
