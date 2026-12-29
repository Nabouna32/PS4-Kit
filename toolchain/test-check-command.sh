#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp/toolchain" "$tmp/export SDK"
mkdir "$tmp/scripts"
cp "$root/scripts/disk_guard.py" "$tmp/scripts/"
cp "$root/ps4-kit" "$tmp/ps4-kit"
export RESULT="$tmp/result"
cat > "$tmp/toolchain/check-runtime.sh" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
printf '%s\n' "$#" "$@" > "$RESULT"
STUB

for option in -h --help; do
    bash "$tmp/ps4-kit" check "$option" > "$tmp/output" 2> "$tmp/error"
    grep -Fxq 'Usage : ./ps4-kit check [DOSSIER_SDK]' "$tmp/output"
    test ! -s "$tmp/error"
    test ! -e "$RESULT"
done

expect_usage_error() {
    local expected=$1 status=0
    shift
    bash "$tmp/ps4-kit" check "$@" > "$tmp/output" 2> "$tmp/error" || status=$?
    test "$status" -eq 2
    test ! -s "$tmp/output"
    grep -Fxq -- "$expected" "$tmp/error"
    test ! -e "$RESULT"
}
touch "$tmp/file"
for invalid in "$tmp/absent" "$tmp/file"; do
    expect_usage_error "Dossier SDK inaccessible ou invalide : $invalid" "$invalid"
done
expect_usage_error 'Usage : ./ps4-kit check [DOSSIER_SDK]' "$tmp/export SDK" second

bash "$tmp/ps4-kit" check
printf '0\n' | cmp - "$RESULT"
(
    cd "$tmp"
    bash ./ps4-kit check 'export SDK'
)
printf '1\n%s\n' "$(realpath -e -- "$tmp/export SDK")" | cmp - "$RESULT"
echo 'PASS check : aide, erreurs et transmission des arguments'
