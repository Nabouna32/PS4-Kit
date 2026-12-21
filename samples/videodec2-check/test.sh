#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/mock.c" <<'C'
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#define main probe_main
#include "main.c"
#undef main
static int mode;
static int queries;
int32_t sceSysmoduleLoadModule(uint32_t id)
{
    assert(id == 0xcf);
    return mode == 1 ? -1 : 0;
}
int32_t sceVideodec2QueryComputeMemoryInfo(ComputeInfo *p)
{
    queries++;
    assert(p->size == 24 && !p->bytes && !p->address);
    p->bytes = mode == 3 ? 0 : 65536;
    if (mode == 4) p->size++;
    if (mode == 5) p->address = p;
    return mode == 2 ? -2 : 0;
}
int main(void)
{
    for (mode = 0; mode < 6; ++mode) {
        queries = 0;
        assert(probe_main() == (mode != 0));
        assert(queries == (mode != 1));
    }
}
C
clang-22 -Wall -Wextra -Werror -I. -DBUILD_ID='"HOST"' "$tmp/mock.c" -o "$tmp/check"
cd "$tmp"
./check
test "$(grep -c 'END FAIL' vd2-156.log)" = 5
test "$(grep -c 'END PASS' vd2-156.log)" = 1
