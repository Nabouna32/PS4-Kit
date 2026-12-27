#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 FFMPEG DVDAUTHOR GENISOIMAGE OUTPUT" >&2; exit 2; }
ffmpeg=$1 author=$2 generator=$3 tmp=$4
test -d "$tmp"
test ! -e "$tmp/dvd"
test ! -e "$tmp/original.iso"
test ! -e "$tmp/original.mpg"
    for tool in "$ffmpeg" "$author" "$generator"; do test -x "$tool"; done
    "$ffmpeg" -version > "$tmp/ffmpeg-version.txt"
    grep -F 'ffmpeg version 7.0.2' "$tmp/ffmpeg-version.txt"
    "$generator" --version | grep -F 'genisoimage 1.1.11'
    "$ffmpeg" -v error -f lavfi -i testsrc2=size=720x576:rate=25:duration=1 \
        -f lavfi -i sine=frequency=1000:sample_rate=48000:duration=1 \
        -target pal-dvd -aspect 4:3 -threads 1 -n "$tmp/original.mpg"
    cat > "$tmp/author.xml" <<EOF
<dvdauthor dest="$tmp/dvd">
  <vmgm />
  <titleset><titles><video format="pal" aspect="4:3"/><audio lang="en"/>
    <pgc><vob file="$tmp/original.mpg"/></pgc>
  </titles></titleset>
</dvdauthor>
EOF
    VIDEO_FORMAT=PAL "$author" -x "$tmp/author.xml" > "$tmp/author.log" 2>&1 || { cat "$tmp/author.log"; exit 1; }
    grep -F 'DVDAuthor::dvdauthor, version 0.7.2.' "$tmp/author.log"
    "$generator" -quiet -dvd-video -V PS4KIT_DVD_TEST -o "$tmp/original.iso" "$tmp/dvd"
    sha256sum "$tmp/original.iso" "$tmp/dvd/VIDEO_TS/"* > "$tmp/image.sha256"
    cat "$tmp/image.sha256"
