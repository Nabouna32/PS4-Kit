#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 3 ] || { echo "Usage : $0 GO ARCHIVE OUTPUT" >&2; exit 2; }
go=$(realpath -e "$1") archive=$(realpath -e "$2") out=$3
toolchain=$(cd "$(dirname "$0")" && pwd)
[[ "$out" =~ ^/[a-zA-Z0-9._/-]+$ ]]
test ! -e "$out"
read -r commit sha license go_sha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["commit"],j["sha256"],j["license_sha256"],j["go_sha256"])' "$toolchain/create-fself.lock.json")"
printf '%s  %s\n' "$sha" "$archive" "$go_sha" "$go" | sha256sum -c -
test "$("$go" version)" = 'go version go1.26.8 linux/amd64'
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/create-fself-$commit"
printf '%s  %s\n' "$license" "$src/LICENSE" | sha256sum -c -
export GOTOOLCHAIN=local GOPROXY=off GOSUMDB=off CGO_ENABLED=0 GOOS=linux GOARCH=amd64
export GOCACHE="$out/go-cache" GOMODCACHE="$out/go-modcache" GOWORK=off
unset GOFLAGS
cp "$toolchain/create-fself-section-offset-test.go" "$src/pkg/oelf/section_offset_test.go"
# Le témoin doit reproduire le défaut sur les sources amont inchangées.
rc=0
(cd "$src/pkg/oelf"; "$go" test -mod=readonly -run 'TestRewriteDynamicSectionHeader' -v) > "$out/baseline.log" 2>&1 || rc=$?
test "$rc" = 1
grep -F 'index 1024: section incorrecte ou données tierces modifiées' "$out/baseline.log"
grep -F 'section absente acceptée' "$out/baseline.log"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/create-fself-f2da622-section-offset.patch"
(cd "$src/pkg/oelf"; "$go" test -mod=readonly -run 'TestRewriteDynamicSectionHeader' -v) | tee "$out/patched.log"
mkdir -p "$out/prefix/bin" "$out/prefix/share/licenses/create-fself"
(
 cd "$src/cmd/create-fself"
 "$go" build -trimpath -buildvcs=false -mod=readonly -modfile=go-linux.mod -o "$out/prefix/bin/create-fself"
)
cp "$src/LICENSE" "$out/prefix/share/licenses/create-fself/"
cp "$toolchain/create-fself.lock.json" "$toolchain/create-fself-f2da622-section-offset.patch" "$toolchain/create-fself-section-offset-test.go" "$out/prefix/share/"
printf '%s\n' 'Candidat outillage hôte Linux amd64 ; correction section ELF uniquement. Aucun SDK actif modifié.' > "$out/prefix/share/create-fself-contract"
(
 cd "$out/prefix"
 find . -type f ! -path './share/create-fself-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/create-fself-artifacts.sha256
)
