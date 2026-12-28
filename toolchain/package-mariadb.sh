#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 5 ] || { echo "Usage : $0 MODE BUILD_OUTPUT OPENSSL ZLIB ZSTD" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") openssl=$(realpath -e "$3") zlib=$(realpath -e "$4") zstd=$(realpath -e "$5")
toolchain=$(cd "$(dirname "$0")" && pwd)
prefix="$out/prefix" src="$out/mariadb-connector-c-3.4.12-src"
test ! -e "$prefix"
grep -Fx "$mode" "$openssl/share/openssl-profile"
grep -Fx "$mode" "$zstd/share/zstd-profile"
(cd "$openssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
(cd "$zstd"; sha256sum --quiet -c share/zstd-artifacts.sha256)
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-verify"
cmp "$out/zlib-identity" "$out/zlib-verify"
cmp "$out/zlib-identity" "$openssl/share/openssl-zlib.identity"
grep -Fx '#define DEFAULT_SSL_VERIFY_SERVER_CERT 1' "$out/build/include/ma_config.h"
grep -Fx '#define ENABLED_LOCAL_INFILE LOCAL_INFILE_MODE_OFF' "$out/build/include/ma_config.h"
grep -E '^-- Dynamic PLUGINS *$' "$out/configure.log"
archive="$out/build/libmariadb/libmariadb.a"
test -s "$archive"
llvm-ar-22 t "$archive" >"$out/members.txt"
grep -Eq '^ge_scalarmult_base[.]c[.](o|obj)$' "$out/members.txt"
if grep -Ev '^[a-zA-Z0-9_]+[.]c[.](o|obj)$' "$out/members.txt"; then exit 1; fi
undefined=$(llvm-nm-22 -u "$archive")
if grep -Eq '[[:space:]](dlopen|dlsym|dlclose)$' <<< "$undefined"; then echo "Plugin dynamique lie" >&2; exit 1; fi
mkdir -p "$prefix/include/mariadb/mysql" "$prefix/include/mariadb/mariadb" "$prefix/lib/pkgconfig" "$prefix/lib/cmake/MariaDB" "$prefix/share/licenses/mariadb"
cp "$src/include/"{mariadb_com.h,mysql.h,mariadb_stmt.h,ma_pvio.h,ma_tls.h,ma_list.h,errmsg.h,mariadb_dyncol.h,mariadb_ctype.h,mariadb_rpl.h,mysqld_error.h} "$prefix/include/mariadb/"
cp "$src/include/ma_compress.h" "$prefix/include/mariadb/"
patch -p1 --fuzz=0 -d "$prefix/include/mariadb" < "$toolchain/mariadb-3.4.12-public-compress.patch"
cp "$src/include/mysql/"{client_plugin.h,plugin_auth.h} "$prefix/include/mariadb/mysql/"
cp "$src/include/mariadb/ma_io.h" "$prefix/include/mariadb/mariadb/"
cp "$out/build/include/mariadb_version.h" "$prefix/include/mariadb/"
cp "$archive" "$prefix/lib/libmariadb.a"
cp "$src/COPYING.LIB" "$prefix/share/licenses/mariadb/"
cp "$toolchain/mariadb-connector-c.lock.json" "$toolchain/mariadb-3.4.12-static-fd.patch" "$toolchain/mariadb-3.4.12-public-compress.patch" "$prefix/share/"
cp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
cp "$out/build/include/ma_config.h" "$prefix/share/mariadb-config.h"
printf '%s\n' "$mode" > "$prefix/share/mariadb-profile"
sha256sum "$openssl/share/openssl-artifacts.sha256" | cut -d' ' -f1 > "$prefix/share/mariadb-openssl.sha256"
sha256sum "$zstd/share/zstd-artifacts.sha256" | cut -d' ' -f1 > "$prefix/share/mariadb-zstd.sha256"
cp "$out/zlib-identity" "$prefix/share/mariadb-zlib.identity"
cat > "$prefix/lib/pkgconfig/libmariadb.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include/mariadb
Name: libmariadb
Description: MariaDB Connector/C static client
Version: 3.4.12
Libs: -L${libdir} -lmariadb
Cflags: -I${includedir}
Requires.private: openssl = 3.5.10, zlib = 1.4, libzstd = 1.6.0
PC
if [ "$mode" = host ]; then echo 'Libs.private: -pthread -lm -ldl' >> "$prefix/lib/pkgconfig/libmariadb.pc"; else echo 'Libs.private: -pthread -lm -lSceNet' >> "$prefix/lib/pkgconfig/libmariadb.pc"; fi
cp "$toolchain/MariaDBConfig.cmake" "$prefix/lib/cmake/MariaDB/"
cat > "$out/version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/MariaDB/MariaDBConfigVersion.cmake" VERSION 3.4.12 COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/version.cmake"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/mariadb-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/mariadb-artifacts.sha256)
