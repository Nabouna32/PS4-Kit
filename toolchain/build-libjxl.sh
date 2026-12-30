#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[[ $# == 7 ]] || { echo "Usage : $0 MODE SDK ARCHIVE OUT HWY BROTLI LCMS2" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4 hwy=$5 brotli=$6 lcms=$7
for path in "$sdk" "$archive" "$out" "$hwy" "$brotli" "$lcms"; do
  [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ && "$(realpath -m "$path")" == "$path" ]] || exit 2
done
read -r version commit sha notice patents authors < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","commit","sha256","license_sha256","patents_sha256","authors_sha256")))' "$toolchain/libjxl.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_CXX_COMPILER=clang++-"$major" "-DCMAKE_CXX_FLAGS=-march=btver2 -DHWY_COMPILE_ONLY_STATIC=1 -DHWY_BASELINE_TARGETS=HWY_SSE4");;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; type="${mode^}"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_CXX_FLAGS=-DHWY_COMPILE_ONLY_STATIC=1 -DHWY_BASELINE_TARGETS=HWY_SSE4");;
 *) exit 2;;
esac
# Garder symboles et diagnostics Debug, mais éviter les grandes piles
# temporaires des chemins SIMD non optimisés. Un dépassement du budget
# SDK de 5632 octets reste une erreur, pas un warning masqué.
if [[ $mode == debug ]]; then
  args+=("-DCMAKE_CXX_FLAGS_DEBUG=-O1 -g -Werror=frame-larger-than")
elif [[ $mode == release ]]; then
  args+=("-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG -Werror=frame-larger-than")
fi
export PKG_CONFIG_LIBDIR="$hwy/lib/pkgconfig:$brotli/lib/pkgconfig:$lcms/lib/pkgconfig"
python3 -B - "$toolchain/libjxl.lock.json" "$mode" "$sdk" "$hwy" "$brotli" "$lcms" <<'PYDEPS'
import hashlib,json,sys,subprocess
from pathlib import Path
lock=json.loads(Path(sys.argv[1]).read_text());mode=sys.argv[2];sdk=Path(sys.argv[3])
def require(condition,message):
 if not condition: raise ValueError(message)
if mode!="host":
 require(hashlib.sha256((sdk/"sdk-manifest.json").read_bytes()).hexdigest()==lock["sdk_manifest_sha256"],"SDK exact requis")
for name, path in zip(("highway","brotli","lcms2"),map(Path,sys.argv[4:])):
 require((path/"share"/(name+"-profile")).read_text().strip()==mode,f"Profil {name} divergent")
 manifest=path/"share"/(name+"-artifacts.sha256")
 if mode!="host":
  require(hashlib.sha256(manifest.read_bytes()).hexdigest()==lock["providers"][name]["profiles"][mode],f"Manifeste {name} divergent")
 subprocess.run(["sha256sum","-c","--quiet",str(manifest)],cwd=path,check=True)
for mod,version,root in (("libhwy","1.4.0",Path(sys.argv[4])),("libbrotlienc","1.2.1",Path(sys.argv[5])),("libbrotlidec","1.2.1",Path(sys.argv[5])),("lcms2","2.20",Path(sys.argv[6]))):
 require(subprocess.check_output(["pkg-config","--modversion",mod],text=True).strip()==version,f"Version {mod} différente")
 require(Path(subprocess.check_output(["pkg-config","--path",mod],text=True).strip()) == root/"lib/pkgconfig"/(mod+".pc"),f"Chemin {mod} différent")
PYDEPS
identity=$( { printf '%s\n' "$mode"; sha256sum "$archive" "$toolchain/libjxl.lock.json" "$toolchain/libjxl-0.13.0-lcms2-pc.patch" "$sdk/sdk-manifest.json" "$hwy/share/highway-artifacts.sha256" "$brotli/share/brotli-artifacts.sha256" "$lcms/share/lcms2-artifacts.sha256"; } | sha256sum | cut -d' ' -f1)
src="$out/libjxl-$commit"
if [[ ! -e $out ]]; then
  mkdir "$out"
  tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
  printf '%s  %s\n' "$notice" "$src/LICENSE" "$patents" "$src/PATENTS" "$authors" "$src/AUTHORS" | sha256sum -c -
  patch -d "$src" -p1 --fuzz=0 < "$toolchain/libjxl-0.13.0-lcms2-pc.patch"
  printf '%s\n' "$identity" > "$out/.source-identity"
else
  [[ -f $out/.source-identity && ! -L $out/.source-identity && $(cat "$out/.source-identity") == "$identity" ]] || { echo "Workspace JXL d'identité différente" >&2; exit 2; }
fi
prefix="$out/prefix"
hwy_flags=()
for target in AVX2 AVX3 AVX3_DL AVX3_SPR AVX3_ZEN4 EMU128 NEON NEON_BF16 NEON_WITHOUT_AES PPC10 PPC8 PPC9 RVV SCALAR SSE2 SSSE3 SVE SVE_256 SVE2 SVE2_128 WASM WASM_EMU256 Z14 Z15; do
  hwy_flags+=("-DJPEGXL_ENABLE_HWY_$target=OFF")
done
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" "${hwy_flags[@]}" \
  -DJPEGXL_ENABLE_HWY_SSE4=ON -DCMAKE_BUILD_TYPE="$type" -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DJPEGXL_STATIC=OFF -DJPEGXL_ENABLE_TOOLS=OFF -DJPEGXL_ENABLE_DEVTOOLS=OFF -DJPEGXL_ENABLE_EXAMPLES=OFF \
  -DJPEGXL_ENABLE_BENCHMARK=OFF -DJPEGXL_ENABLE_FUZZERS=OFF -DJPEGXL_ENABLE_DOXYGEN=OFF -DJPEGXL_ENABLE_MANPAGES=OFF -DJPEGXL_ENABLE_JNI=OFF \
  -DJPEGXL_ENABLE_SJPEG=OFF -DJPEGXL_ENABLE_OPENEXR=OFF -DJPEGXL_ENABLE_SKCMS=OFF -DJPEGXL_ENABLE_TCMALLOC=OFF -DJPEGXL_ENABLE_PLUGINS=OFF \
  -DJPEGXL_ENABLE_TRANSCODE_JPEG=ON -DJPEGXL_ENABLE_BOXES=ON -DJPEGXL_ENABLE_VIEWERS=OFF -DJPEGXL_ENABLE_WASM_THREADS=OFF \
  -DJPEGXL_FORCE_SYSTEM_HWY=ON -DJPEGXL_FORCE_SYSTEM_BROTLI=ON -DJPEGXL_FORCE_SYSTEM_LCMS2=ON -DPKG_CONFIG_USE_CMAKE_PREFIX_PATH=OFF \
  -DHWY_INCLUDE_DIR="$hwy/include" -DHWY_LIBRARY="$hwy/lib/libhwy.a" -DHWY_DEBUG_LIBRARY="$hwy/lib/libhwy.a" \
  -DBROTLI_INCLUDE_DIR="$brotli/include" -DBROTLICOMMON_LIBRARY="$brotli/lib/libbrotlicommon.a" -DBROTLICOMMON_DEBUG_LIBRARY="$brotli/lib/libbrotlicommon.a" \
  -DBROTLIENC_LIBRARY="$brotli/lib/libbrotlienc.a" -DBROTLIENC_DEBUG_LIBRARY="$brotli/lib/libbrotlienc.a" \
  -DBROTLIDEC_LIBRARY="$brotli/lib/libbrotlidec.a" -DBROTLIDEC_DEBUG_LIBRARY="$brotli/lib/libbrotlidec.a" \
  -DLCMS2_INCLUDE_DIR="$lcms/include" -DLCMS2_LIBRARY="$lcms/lib/liblcms2.a" -DLCMS2_DEBUG_LIBRARY="$lcms/lib/liblcms2.a"
# Every C++ translation unit gets the explicit mask and target stack guard.
python3 -B - "$out/build/compile_commands.json" "$mode" <<'PYFLAGS'
import json,shlex,sys
entries=[x for x in json.load(open(sys.argv[1])) if x["file"].endswith((".cc",".cpp",".cxx"))]
if not entries: raise ValueError("Graphe C++ JXL absent")
required={"-DHWY_COMPILE_ONLY_STATIC=1","-DHWY_BASELINE_TARGETS=HWY_SSE4"}
if sys.argv[2]!="host": required.add("-Werror=frame-larger-than")
for entry in entries:
 if not required<=set(shlex.split(entry["command"])):
  raise ValueError("Masque SIMD ou garde pile absent : "+entry["file"])
print(f"{len(entries)} commandes C++ : masque SIMD et profil exacts")
PYFLAGS
cmake --build "$out/build" --target jxl jxl_cms jxl_threads --parallel "${JOBS:-6}"
cmake --install "$out/build"
test -z "$(find "$prefix" -type l -print -quit)"
test -z "$(find "$prefix" -name '*.so*' -print -quit)"
test "$(find "$prefix/lib" -name '*.a' -printf '%f\n' | sort | tr '\n' ' ')" = "libjxl.a libjxl_cms.a libjxl_threads.a "
python3 -B - "$prefix" <<'PYPC'
from pathlib import Path
import sys
prefix=Path(sys.argv[1])
for name in ("libjxl","libjxl_cms","libjxl_threads"):
 p=prefix/"lib/pkgconfig"/(name+".pc");text=p.read_text()
 if text.count("prefix=")<1: raise ValueError("Préfixe pkg-config absent")
 text="\n".join("prefix=${pcfiledir}/../.." if line.startswith("prefix=") else line for line in text.splitlines())+"\n"
 if name=="libjxl":
  if "Requires: libhwy libbrotlienc libbrotlidec libjxl_cms" not in text: raise ValueError("Fermeture JXL inattendue")
  text=text.replace("Requires: libhwy libbrotlienc libbrotlidec libjxl_cms","Requires: libhwy = 1.4.0, libbrotlienc = 1.2.1, libbrotlidec = 1.2.1, libjxl_cms = 0.13.0")
 if name=="libjxl_cms":
  if "Requires: lcms2" not in text: raise ValueError("Fermeture CMS inattendue")
  text=text.replace("Requires: lcms2","Requires: lcms2 = 2.20, libhwy = 1.4.0")
 p.write_text(text)
PYPC
mkdir -p "$prefix/share/licenses/libjxl"
cp "$src/LICENSE" "$src/PATENTS" "$src/AUTHORS" "$prefix/share/licenses/libjxl/"
cp "$toolchain/libjxl.lock.json" "$toolchain/libjxl-0.13.0-lcms2-pc.patch" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libjxl-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
for name in highway brotli lcms2; do
 case "$name" in highway) path=$hwy;; brotli) path=$brotli;; lcms2) path=$lcms;; esac
 printf '%s  %s-artifacts.sha256\n' "$(sha256sum "$path/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name"
done > "$prefix/share/libjxl-dependencies.sha256"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" || true)"
(cd "$prefix"; find . -type f ! -path './share/libjxl-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libjxl-artifacts.sha256)
