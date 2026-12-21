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
static int order;
static _Alignas(16384) char buffer[65536];
size_t sceKernelGetDirectMemorySize(void) { return 1 << 24; }
int sceKernelAllocateDirectMemory(off_t a, off_t b, size_t n, size_t align, int t, off_t *p)
{
    assert(!a && b == 1 << 24 && n == sizeof(buffer) && align == 16384 && !t);
    order = 1;
    *p = 0;
    return mode == 6;
}
int sceKernelMapDirectMemory(void **p, size_t n, int prot, int flags, off_t off, size_t align)
{
    assert(order == 1 && n == sizeof(buffer) && prot == 0x33 && !flags && !off && align == 16384);
    *p = buffer;
    order = 2;
    return mode == 7;
}
int sceVideodec2AllocateComputeQueue(const QueueConfig *c, const ComputeInfo *m, void **p)
{
    assert(order == 2 && c->size == 16 && !c->pipe && !c->queue);
    assert(m->address == buffer && m->bytes == sizeof(buffer));
    order = 3;
    if (mode != 8 && mode != 12) *p = buffer;
    return mode == 8;
}
int sceVideodec2ReleaseComputeQueue(void *p)
{
    assert(order == 3 && p == buffer);
    order = 4;
    return mode == 9;
}
int sceKernelMunmap(void *p, size_t n)
{
    assert(order == (mode == 8 ? 3 : 4) && p == buffer && n == sizeof(buffer));
    order = 5;
    return mode == 10;
}
int sceKernelReleaseDirectMemory(off_t offset, size_t n)
{
    assert(order == (mode == 7 ? 2 : 5) && !offset && n == sizeof(buffer));
    order = 6;
    return mode == 11;
}
int __real_socket(int, int, int);
int __wrap_socket(int a, int b, int c)
{
    if (mode == 13) { errno = EACCES; return -1; }
    return __real_socket(a, b, c);
}
int32_t sceSysmoduleLoadModule(uint32_t id)
{
    assert(id == 0xcf);
    return mode == 1 ? -1 : 0;
}
int32_t sceVideodec2QueryComputeMemoryInfo(ComputeInfo *p)
{
    queries++;
    assert(p->size == 24 && !p->bytes && !p->address);
    p->bytes = mode == 3 ? 0 : mode == 14 ? UINT64_MAX : 65535;
    if (mode == 4) p->size++;
    if (mode == 5) p->address = p;
    return mode == 2 ? -2 : 0;
}
int main(void)
{
    for (mode = 0; mode < 15; ++mode) {
        queries = 0; order = 0;
        assert(probe_main() == (mode != 0));
        assert(queries == (mode != 1));
        const int expected[] = {6,0,0,0,0,0,1,6,6,4,5,6,3,6,0};
        assert(order == expected[mode]);
    }
}
C
clang-22 -Wall -Wextra -Werror -Wl,--wrap=socket -I. -DBUILD_ID='"HOST"' "$tmp/mock.c" -o "$tmp/check"
cd "$tmp"
./check
test "$(grep -c 'END FAIL' vd2-158.log)" = 13
test "$(grep -c 'END PASS' vd2-158.log)" = 2
test "$(grep -c "NET PASS" vd2-158.log)" = 14
