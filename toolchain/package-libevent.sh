#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
[[ $# == 3 ]] || { echo "Usage : $0 MODE SDK OUT" >&2; exit 2; }
mode=$1 sdk=$2 out=$(realpath -e "$3")
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
read -r release version license patchsha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("release","version","license_sha256","patch_sha256")))' "$toolchain/libevent.lock.json")
patch_file="$toolchain/libevent-2.1.13-orbis-descriptors-entropy.patch"
src="$out/libevent-$release"
prefix="$out/prefix"
printf '%s  %s\n' "$license" "$src/LICENSE" "$patchsha" "$patch_file" | sha256sum -c -
cmake --install "$out/build"
for lib in event event_core event_extra event_pthreads; do test -s "$prefix/lib/lib$lib.a"; done
test ! -e "$prefix/lib/libevent_openssl.a"
config="$prefix/include/event2/event-config.h"
grep -Eq '^#define EVENT__HAVE_PTHREADS 1$' "$config"
grep -Eq '^#define EVENT__HAVE_(POLL|SELECT) 1$' "$config"
if [[ $mode != host ]]; then
  if grep -Eq '^#define EVENT__HAVE_(KQUEUE|WORKING_KQUEUE|EPOLL|DEVPOLL|EVENTFD|PIPE2|ACCEPT4|EPOLL_CREATE1|EPOLL_CTL) 1$' "$config"; then
    echo "Backend ou création atomique non qualifiés" >&2; exit 1
  fi
fi
mkdir -p "$prefix/share/licenses/libevent" "$prefix/lib/pkgconfig"
# RPC code generation is a host tool; target packages contain only target
# libraries and their metadata. The host profile preserves the upstream tool.
if [[ $mode != host ]]; then
  rm -- "$prefix/bin/event_rpcgen.py"
  rmdir -- "$prefix/bin"
fi
cp "$src/LICENSE" "$prefix/share/licenses/libevent/"
cp "$toolchain/libevent.lock.json" "$patch_file" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libevent-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
# Use exact relocatable pkg-config metadata. Legacy combined event is retained
# for upstream consumers; the modular extra and pthreads depend only on core.
for lib in event event_core event_extra event_pthreads; do
  pc="$prefix/lib/pkgconfig/lib$lib.pc"
  test -s "$pc"
  sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' \
    -e "s|^Version:.*$|Version: $version|" -e 's|^Libs.private:.*$|Libs.private: -pthread|' \
    -e 's|^Cflags:.*$|Cflags: -I${includedir}|' -e 's|^Requires:.*$|Requires:|' "$pc"
  if [[ $lib == event_extra || $lib == event_pthreads ]]; then
    sed -i "/^Requires:$/a Requires.private: libevent_core = $version" "$pc"
  fi
  if [[ $mode != host && ( $lib == event || $lib == event_core ) ]]; then
    sed -i 's|^Libs.private: -pthread$|Libs.private: -pthread -lSceNet|' "$pc"
  fi
done
# Upstream installation uses the exported targets, not a second core.
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libevent-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libevent-artifacts.sha256)
