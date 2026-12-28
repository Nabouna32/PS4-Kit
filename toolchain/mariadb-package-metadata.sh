#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Métadonnées relatives communes à la construction et au repack immuable.
mariadb_write_metadata() {
    local mode=$1 prefix=$2 toolchain
    toolchain=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
    case "$mode" in host|debug|release) ;; *) return 2;; esac
    cat > "$prefix/lib/pkgconfig/libmariadb.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: libmariadb
Description: MariaDB Connector/C static client
Version: 3.4.12
Libs: -L${libdir} -lmariadb
Cflags: -I${includedir} -I${includedir}/mariadb
Requires.private: openssl = 3.5.10, zlib = 1.4, libzstd = 1.6.0
PC
    if [ "$mode" = host ]; then
        echo 'Libs.private: -pthread -lm -ldl' >> "$prefix/lib/pkgconfig/libmariadb.pc"
    else
        echo 'Libs.private: -pthread -lm -lSceNet' >> "$prefix/lib/pkgconfig/libmariadb.pc"
    fi
    cp "$toolchain/MariaDBConfig.cmake" "$prefix/lib/cmake/MariaDB/"
}
