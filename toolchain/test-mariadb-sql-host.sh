#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Serveur hôte éphémère, jamais installé, jamais exposé hors de loopback.
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
umask 077
usage() {
    echo "Usage : $0 MARIADB_HOST OPENSSL_HOST ZLIB_HOST ZSTD_HOST DEB_DIR OUTPUT_NEUF [--probe-cxx SOURCE.cpp --include-dir DIR]" >&2
    exit 2
}
[ "$#" = 6 ] || [ "$#" = 10 ] || usage
test "$(id -u)" -ne 0
prefix=$(realpath -e "$1") ssl=$(realpath -e "$2") zlib=$(realpath -e "$3") zstd=$(realpath -e "$4") debs=$(realpath -e "$5") out=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
shift 6
compiler=clang-${llvm_major}
probe_source="$toolchain/test-mariadb-sql-host.c"
probe_flags=(-std=c17)
if [ "$#" != 0 ]; then
    [ "$1" = --probe-cxx ] && [ "$3" = --include-dir ] || usage
    # Le témoin C++ est du code de confiance explicitement choisi par l'appelant.
    # Aucune commande, option de compilation libre ou binaire fourni n'est accepté.
    probe_source=$(realpath -e -- "$2") || usage
    probe_include=$(realpath -e -- "$4") || usage
    [[ -f "$probe_source" && "$probe_source" = *.cpp && -d "$probe_include" ]] || usage
    compiler=clang++-${llvm_major}
    probe_flags=(-std=c++20 "-I$probe_include")
fi
[[ "$out" =~ ^/[a-zA-Z0-9._/-]+$ ]]
test ! -e "$out" && test ! -L "$out"
mkdir "$out"
out=$(realpath "$out")
w=$(mktemp -d "$out/.fixture.XXXXXX")
pid=
stop() {
    if [ -n "$pid" ]; then
        local child=$pid
        pid=
        if kill -0 "$child" 2>/dev/null; then kill -TERM "$child"; fi
        for _ in {1..50}; do kill -0 "$child" 2>/dev/null || break; sleep 0.1; done
        if kill -0 "$child" 2>/dev/null; then kill -KILL "$child"; wait "$child" || true; return 1; fi
        wait "$child"
    fi
}
cleanup() {
    local rc=$?
    stop || rc=1
    # Répertoire unique, neuf et créé uniquement par ce script.
    case "$w" in "$out"/.fixture.*) rm -rf -- "$w";; *) rc=1;; esac
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
[ "${#w}" -le 75 ] || { echo "Chemin trop long pour les sockets de test" >&2; exit 2; }
mkdir "$w/root" "$w/data" "$w/tmp" "$w/home"
python3 -B - "$toolchain" "$debs" "$w/root" <<'PY'
import hashlib,json,subprocess,sys
from pathlib import Path
toolchain,debs,root=map(Path,sys.argv[1:])
lock=json.loads((toolchain/"mariadb-sql-host-fixture.lock.json").read_text())
for name, record in lock["packages"].items():
    candidates=[]
    for path in debs.glob("*.deb"):
        if path.is_symlink():
            continue
        def field(key):
            return subprocess.check_output(["dpkg-deb","-f",str(path),key],text=True).strip()
        if field("Package")==name and field("Version")==record["version"]:
            candidates.append(path)
    if len(candidates)!=1 or hashlib.sha256(candidates[0].read_bytes()).hexdigest()!=record["sha256"]:
        raise SystemExit(f"Paquet hôte non attesté : {name}")
    subprocess.run(["dpkg-deb","-x",str(candidates[0]),str(root)],check=True)
    print(f"Fixture {name} {record['version']} SHA-256 vérifié")
PY
python3 -B - "$toolchain" "$prefix" <<'PY'
import hashlib,json,runpy,sys
from pathlib import Path
toolchain,prefix=map(Path,sys.argv[1:])
lock=json.loads((toolchain/"mariadb-layout-compatibility.json").read_text())
manifest=prefix/"share/mariadb-artifacts.sha256"
if hashlib.sha256(manifest.read_bytes()).hexdigest()!=lock["profiles"]["host"]["repack_manifest_sha256"]:
    raise SystemExit("Paquet MariaDB hôte non attesté")
runpy.run_path(str(toolchain/"verify-mariadb-layout.py"))["verify"](prefix,"host")
PY
(cd "$ssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
(cd "$zstd"; sha256sum --quiet -c share/zstd-artifacts.sha256)
test "$(sha256sum "$ssl/share/openssl-artifacts.sha256" | cut -d' ' -f1)" = "$(cat "$prefix/share/mariadb-openssl.sha256")"
test "$(sha256sum "$zstd/share/zstd-artifacts.sha256" | cut -d' ' -f1)" = "$(cat "$prefix/share/mariadb-zstd.sha256")"
"$toolchain/check-zlib-provider.sh" host "$zlib" | cmp - "$prefix/share/mariadb-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ssl/lib/pkgconfig:$zlib/lib/pkgconfig:$zstd/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR PS4_KIT_MODE
pkg-config --exact-version=3.4.12 libmariadb
test "$(realpath "$(pkg-config --path libmariadb)")" = "$prefix/lib/pkgconfig/libmariadb.pc"
read -r -a cflags <<<"$(pkg-config --static --cflags libmariadb)"
read -r -a libs <<<"$(pkg-config --static --libs libmariadb)"
probe=$w/probe
# Empreinte du code effectivement remis au compilateur, sans chemin privé.
sha256sum < "$probe_source" | cut -d' ' -f1 > "$out/probe-source.sha256"
"$compiler" -Wall -Wextra -Werror -H "${cflags[@]}" "${probe_flags[@]}" "$probe_source" -Wl,-t "${libs[@]}" -o "$probe" >"$out/link.log" 2>&1 || { tail -30 "$out/link.log"; exit 1; }
for archive in "$prefix/lib/libmariadb.a" "$ssl/lib/libssl.a" "$ssl/lib/libcrypto.a" "$zlib/lib/libz.a" "$zstd/lib/libzstd.a"; do
    selected=$(grep -m1 -F "/${archive##*/}" "$out/link.log" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$archive"
done
header=$(grep -m1 -E '^[.]+ .*/mariadb/mysql[.]h$' "$out/link.log" | sed -E 's/^[.]+ //')
test "$(realpath "$header")" = "$prefix/include/mariadb/mysql.h"
r=$w/root
share=$r/usr/share/mariadb
server=$r/usr/sbin/mariadbd
# Dépendances natives de la distribution hôte + les deux bibliothèques extraites.
export LD_LIBRARY_PATH="$r/usr/lib/x86_64-linux-gnu:$r/lib/x86_64-linux-gnu"
export HOME="$w/home" TMPDIR="$w/tmp"
"$server" --no-defaults --version | grep -F '11.8.6-MariaDB-5ubuntu0.1'
ldd "$server" >"$out/server-libraries.log"
if grep -F 'not found' "$out/server-libraries.log"; then exit 1; fi
# Aucun script d'installation exécuté : mode bootstrap natif sur datadir neuf,
# SQL système de la distribution vérifiée, puis une base et un compte fictifs.
{
  echo 'CREATE DATABASE IF NOT EXISTS mysql;'; echo 'USE mysql;'
  echo "SET @auth_root_socket='kit_fixture_admin';"
  cat "$share/mariadb_system_tables.sql" "$share/mariadb_performance_tables.sql" "$share/mariadb_system_tables_data.sql" "$share/fill_help_tables.sql" "$share/maria_add_gis_sp_bootstrap.sql" "$share/mariadb_sys_schema.sql"
  cat <<'SQL'
FLUSH PRIVILEGES;
CREATE DATABASE kit_fixture CHARACTER SET utf8mb4;
CREATE USER 'kit_fixture'@'127.0.0.1' IDENTIFIED BY 'synthetic-only-pass' REQUIRE SSL;
GRANT ALL PRIVILEGES ON kit_fixture.* TO 'kit_fixture'@'127.0.0.1';
SQL
} | timeout 40s "$server" --no-defaults --bootstrap --skip-networking --skip-name-resolve \
  --basedir="$r/usr" --datadir="$w/data" --tmpdir="$w/tmp" --socket="$w/bootstrap.sock" --pid-file="$w/bootstrap.pid" \
  --plugin-dir="$r/usr/lib/mysql/plugin" --lc-messages-dir="$share" --character-sets-dir="$share/charsets" \
  --innodb-buffer-pool-size=32M --innodb-log-file-size=16M --aria-pagecache-buffer-size=16M --key-buffer-size=8M \
  --innodb-use-native-aio=OFF --performance-schema=OFF --event-scheduler=OFF --skip-log-bin --log-error="$out/bootstrap.log"
test -d "$w/data/kit_fixture"
cd "$w"
openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj '/CN=Kit SQL fixture CA' -addext 'basicConstraints=critical,CA:TRUE' -keyout ca.key -out ca.pem >/dev/null 2>&1
openssl req -new -newkey rsa:2048 -nodes -subj '/CN=127.0.0.1' -keyout server.key -out server.csr >/dev/null 2>&1
printf 'subjectAltName=IP:127.0.0.1\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature,keyEncipherment\n' >server.ext
openssl x509 -req -in server.csr -CA ca.pem -CAkey ca.key -CAcreateserial -days 1 -extfile server.ext -out server.pem >/dev/null 2>&1
openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj '/CN=Kit SQL fixture unrelated CA' -addext 'basicConstraints=critical,CA:TRUE' -keyout wrong-ca.key -out wrong-ca.pem >/dev/null 2>&1
openssl verify -CAfile ca.pem -verify_ip 127.0.0.1 server.pem

run() {
    local mode=$1 port socket pidfile log
    port=$(python3 -B -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1]); s.close()')
    socket="$w/$mode.sock"; pidfile="$w/$mode.pid"; log="$out/server-$mode.log"
    test ! -e "$socket" && test ! -e "$pidfile"
    local tls=()
    if [ "$mode" = tls ]; then
        tls=("--ssl-ca=$w/ca.pem" "--ssl-cert=$w/server.pem" "--ssl-key=$w/server.key" --require-secure-transport=ON)
    else
        tls=(--skip-ssl --require-secure-transport=OFF)
    fi
    "$server" --no-defaults --bind-address=127.0.0.1 --port="$port" --skip-name-resolve \
      --basedir="$r/usr" --datadir="$w/data" --tmpdir="$w/tmp" --socket="$socket" --pid-file="$pidfile" \
      --plugin-dir="$r/usr/lib/mysql/plugin" --lc-messages-dir="$share" --character-sets-dir="$share/charsets" \
      --innodb-buffer-pool-size=32M --innodb-log-file-size=16M --aria-pagecache-buffer-size=16M --key-buffer-size=8M \
      --innodb-use-native-aio=OFF --performance-schema=OFF --event-scheduler=OFF --skip-log-bin --max-connections=10 \
      --log-error="$log" "${tls[@]}" >"$out/launch-$mode.log" 2>&1 &
    pid=$!
    for _ in {1..50}; do
        kill -0 "$pid" 2>/dev/null || { tail -12 "$log"; return 1; }
        if [ -S "$socket" ] && [ -f "$pidfile" ] && [ "$(cat "$pidfile")" = "$pid" ] && grep -q 'ready for connections' "$log"; then break; fi
        sleep 0.2
    done
    test -S "$socket" && test "$(cat "$pidfile")" = "$pid"
    grep -q 'ready for connections' "$log"
    # Confirmer le seul listener TCP créé avant toute connexion.
    listeners=$(ss -H -ltnp "sport = :$port")
    test "$(printf '%s\n' "$listeners" | wc -l)" = 1
    printf '%s\n' "$listeners" | grep -F "127.0.0.1:$port" | grep -F "pid=$pid," >/dev/null
    timeout 28s "$probe" "$port" "$w/ca.pem" "$w/wrong-ca.pem" "$mode" | tee "$out/client-$mode.log"
    stop
    test ! -e "$pidfile" && test ! -e "$socket"
}
run tls
run no-tls
echo "Isolated SQL fixture stopped; no persistent service."
