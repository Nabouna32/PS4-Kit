#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/../../toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/mock.c" <<'C'
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#define PEER_IP INADDR_LOOPBACK
#include <unistd.h>
#include <netinet/in.h>
typedef struct sockaddr OrbisNetSockaddr;
typedef socklen_t OrbisNetSocklen_t;
typedef int OrbisNetId;
#define ORBIS_NET_AF_INET AF_INET
#define ORBIS_NET_SOCK_DGRAM SOCK_DGRAM
static int mode, initialized, native_live;
static int sceNetInit(void)
{
    assert(!initialized);
    if (mode == 42) return -1;
    initialized = 1;
    return 0;
}
static void sceNetTerm(void) { assert(initialized && !native_live); initialized = 0; }
static int sceNetSocket(const char *name, int family, int type, int protocol)
{
    assert(initialized && name && !native_live);
    int fd = socket(family, type, protocol);
    native_live = fd >= 0;
    return fd;
}
static int sceNetSocketClose(int fd)
{
    assert(native_live);
    native_live = 0;
    return close(fd);
}
static int sceNetBind(int fd, const struct sockaddr *addr, socklen_t len)
{
    if (mode == 43 && !((const struct sockaddr_in *)addr)->sin_port) return -1;
    return bind(fd, addr, len);
}
static int sceNetGetsockname(int fd, struct sockaddr *addr, socklen_t *len)
{
    int rc = getsockname(fd, addr, len);
    if (mode == 44) *len = 0;
    return rc;
}
#define main probe_main
#include "main.c"
#undef main
static int queries;
static int order;
static _Alignas(16384) char buffer[65536];
static _Alignas(16384) char regions[3][16384];
static int live, allocated, active;
static _Alignas(16384) unsigned char storage[48 * 1024 * 1024];
static int held;
static void *offered;
static unsigned submitted, produced;
static int produce(Ps4KitVd2Frame *f, Ps4KitVd2Picture *p)
{
    assert(f->size == 32 && p->size == 56 && f->bytes >= 3110400);
    f->accepted = mode == 45 ? 2 : mode == 46 ? 0 : 1;
    p->valid = p->count = p->codec = 1;
    p->width = 1920;
    p->height = mode == 23 ? 1088 : 1080;
    p->stride = 1936;
    p->bytes = f->bytes;
    p->base = mode == 23 ? offered : f->base;
    unsigned char *dst = p->base;
    static FILE *raw;
    if (!raw) raw = fopen("frames.nv12", "rb");
    assert(raw && produced < COUNT);
    assert(!fseek(raw, (long)produced * WIDTH * ROWS, SEEK_SET));
    for (unsigned row = 0; row < ROWS; ++row)
        assert(fread(dst + (row < HEIGHT ? row : row + 8) * 1936, 1, WIDTH, raw) == WIDTH);
    if (mode == 24 || (mode == 40 && produced == COUNT - 1)) dst[1079*1936+1919]++;
    if (mode == 25) dst[1627*1936+1919]++;
    if (mode == 26) p->base = storage;
    if (mode == 27) p->bytes = 115200;
    if (mode == 28) p->format = 1;
    if (mode == 29) p->error = 1;
    if (mode == 30) p->stride = UINT32_MAX;
    return mode == 31;
}
int sceVideodec2Decode(void *h, Ps4KitVd2Input *in, Ps4KitVd2Frame *f, Ps4KitVd2Picture *p)
{
    assert(h == regions && active && held && in->size == 48 && submitted < COUNT);
    size_t off = 0;
    for (unsigned i = 0; i < submitted; ++i) off += lengths[i];
    assert(in->bytes == lengths[submitted] && !memcmp(in->data, idr + off, in->bytes));
    unsigned j = submitted % 51;
    unsigned pts = 90000 + 3600 * (submitted - j + (j ? ((j - 1) ^ 1) + 1 : 0));
    assert(in->pts == pts && in->dts == 86400 + 3600 * submitted);
    ++submitted;
    if (mode == 48 && submitted == 1) {
        offered = f->base;
        return 0;
    }
    if (mode == 48) assert(f->base != offered);
    if (mode == 47 && submitted == 1) offered = f->base;
    if (mode == 47 && submitted == 2) {
        int rc = produce(f, p);
        p->base = offered;
        return rc;
    }
    if (mode == 23 || mode == 32 || mode == 37) {
        if (mode == 23 || mode == 37) f->accepted = 1;
        void *previous = offered;
        offered = f->base;
        if (mode == 37 || submitted == 1 || mode == 32) return 0;
        void *next = offered;
        offered = previous;
        int rc = produce(f, p);
        offered = next;
        return rc;
    }
    return produce(f, p);
}
int sceVideodec2GetPictureInfo(const Ps4KitVd2Picture *p, Ps4KitVd2AvcInfo *info, Ps4KitVd2AvcInfo *second)
{
    assert(p->valid && !second && info->size == 120);
    info->valid = mode != 35;
    info->pts = 90000 + 3600 * produced + (mode == 34 || (mode == 49 && produced == COUNT - 1));
    ++produced;
    return mode == 36;
}
int sceVideodec2Flush(void *h, Ps4KitVd2Frame *f, Ps4KitVd2Picture *p)
{
    assert(h == regions && active && held && f->base != offered);
    return mode == 32 ? 0 : produce(f, p);
}
int sceKernelMapNamedFlexibleMemory(void **p, size_t n, int prot, int flags, const char *name)
{
    assert(n == 16384 && prot == 3 && !flags && name);
    if (mode == 20) return -1;
    *p = regions[0];
    live = 1;
    return 0;
}
int sceVideodec2QueryDecoderMemoryInfo(const Ps4KitVd2DecoderConfig *c, Ps4KitVd2DecoderMemory *m)
{
    assert(order == 3 && c->queue == buffer && c->codec == 1 && c->profile == 100);
    assert(c->width == 1920 && c->height == 1080 && m->size == 72);
    m->cpu_bytes = mode == 16 ? UINT64_MAX : 1024;
    m->gpu_bytes = m->shared_bytes = 16384;
    m->frame = 3160000;
    m->alignment = mode == 17 ? 3 : 16384;
    return mode == 15;
}
int sceVideodec2CreateDecoder(const Ps4KitVd2DecoderConfig *c, const Ps4KitVd2DecoderMemory *m, void **p)
{
    assert(c->queue == buffer && live == 7 && allocated == 6);
    assert(m->cpu == regions[0] && m->gpu == regions[1] && m->shared == regions[2]);
    if (mode == 18) return -1;
    if (mode != 21) *p = regions;
    active = 1;
    return 0;
}
int sceVideodec2DeleteDecoder(void *p)
{
    assert(p == regions && active && live == 7);
    if (mode == 19) return -1;
    active = 0;
    return 0;
}
size_t sceKernelGetDirectMemorySize(void) { return mode == 41 ? 1 << 22 : 1 << 26; }
int sceKernelAllocateDirectMemory(off_t a, off_t b, size_t n, size_t align, int t, off_t *p)
{
    if (active) { assert(n <= sizeof(storage) && !t); *p = 65536; return mode == 33; }
    if (order == 3) {
        assert(n == 16384 && (t == 3 || t == 0));
        *p = t == 3 ? 16384 : 32768;
        allocated |= t == 3 ? 2 : 4;
        return 0;
    }
    assert(!a && b == (off_t)sceKernelGetDirectMemorySize() && n == sizeof(buffer) && align == 16384 && !t);
    order = 1;
    *p = 0;
    return mode == 6;
}
int sceKernelMapDirectMemory(void **p, size_t n, int prot, int flags, off_t off, size_t align)
{
    if (active) { assert(off == 65536 && prot == 0x33); *p = storage; held = 1; return 0; }
    if (order == 3) {
        assert(n == 16384 && ((off == 16384 && prot == 0x32) || (off == 32768 && prot == 0x33)));
        if (mode == 22 && off == 32768) return -1;
        *p = regions[off / 16384];
        live |= 1 << (off / 16384);
        return 0;
    }
    assert(order == 1 && n == sizeof(buffer) && prot == 0x33 && !flags && !off && align == 16384);
    *p = buffer;
    order = 2;
    return mode == 7;
}
int sceVideodec2AllocateComputeQueue(const Ps4KitVd2QueueConfig *c, const Ps4KitVd2ComputeInfo *m, void **p)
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
    assert(!active && !allocated && !live);
    order = 4;
    return mode == 9;
}
int sceKernelMunmap(void *p, size_t n)
{
    assert(!active);
    if (p == storage) { assert(held); held = 0; return 0; }
    for (int i = 0; i < 3; ++i) if (p == regions[i]) {
        assert(n == 16384 && (live & (1 << i)));
        live &= ~(1 << i);
        return 0;
    }
    assert(order == (mode == 8 ? 3 : 4) && p == buffer && n == sizeof(buffer));
    order = 5;
    return mode == 10;
}
int sceKernelReleaseDirectMemory(off_t offset, size_t n)
{
    if (offset == 65536) { assert(!held && !active); return 0; }
    if (offset) {
        int bit = 1 << (offset / 16384);
        assert(n == 16384 && !(live & bit) && (allocated & bit));
        allocated &= ~bit;
        return 0;
    }
    assert(order == (mode == 7 ? 2 : 5) && !offset && n == sizeof(buffer));
    order = 6;
    return mode == 11;
}
ssize_t __real_sendto(int, const void *, size_t, int, const struct sockaddr *, socklen_t);
ssize_t __wrap_sendto(int fd, const void *buf, size_t n, int flags, const struct sockaddr *dst, socklen_t len)
{
    unsigned char reply[33];
    assert(n == sizeof reply);
    memcpy(reply, buf, n);
    assert(reply[17] == 'q');
    reply[17] = 'r';
    if (mode == 38 && reply[19] == '2') reply[19] = '1';
    assert(len == sizeof(struct sockaddr_in));
    struct sockaddr_in source = *(const struct sockaddr_in *)dst;
    assert(source.sin_port == htons(55353) && source.sin_addr.s_addr == htonl(0xe00000fbU));
    source.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int peer = socket(AF_INET, SOCK_DGRAM, 0);
    assert(peer >= 0 && !bind(peer, (struct sockaddr *)&source, len));
    struct sockaddr_in to;
    assert(!getsockname(fd, (struct sockaddr *)&to, &len) && to.sin_port);
    to.sin_addr = source.sin_addr;
    ssize_t sent = __real_sendto(peer, reply, n, flags, (struct sockaddr *)&to, len);
    assert(!close(peer));
    return sent;
}
int __real_bind(int, const struct sockaddr *, socklen_t);
int __wrap_bind(int fd, const struct sockaddr *addr, socklen_t length)
{
    if (mode == 39 && ((const struct sockaddr_in *)addr)->sin_port == htons(5353)) {
        errno = EACCES;
        return -1;
    }
    return __real_bind(fd, addr, length);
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
int32_t sceVideodec2QueryComputeMemoryInfo(Ps4KitVd2ComputeInfo *p)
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
    Ps4KitVd2Picture short_frame = {.size = sizeof(Ps4KitVd2Picture), .valid = 1, .count = 1, .codec = 1,
        .width = WIDTH, .height = HEIGHT, .stride = WIDTH, .base = storage, .bytes = WIDTH * ROWS};
    Timings sample = {0};
    assert(!verify_picture(stderr, &short_frame, sizeof storage, 0, &sample));
    short_frame.bytes = WIDTH * CODED * 3 / 2;
    short_frame.height = 1084;
    assert(!verify_picture(stderr, &short_frame, sizeof storage, 0, &sample));
    for (mode = 0; mode < 50; ++mode) {
        if (!CHECK_PIXELS && mode != 0 && mode != 27 && mode != 34 && mode != 37 &&
            mode != 48 && mode != 49) continue;
        submitted = produced = 0; offered = NULL;
        queries = order = live = allocated = active = held = 0;
        assert(probe_main() == (mode != 0 && mode != 23 && mode != 48 && mode != 39));
        assert(!initialized && !native_live);
        assert(queries == (mode != 1));
        const int expected[] = {6,0,0,0,0,0,1,6,6,4,5,6,3,6,0,6,6,6,6,3,6,3,6};
        assert(order == (mode < 23 ? expected[mode] : 6));
    }
}
C
bash generate.sh "$tmp" --keep-raw
for variant in RELEASE DEBUG QUALIFICATION; do
    extra=()
    if [[ $variant == QUALIFICATION ]]; then extra=(-DPS4_KIT_DEBUG=1); fi
    clang-${llvm_major} "${extra[@]}" "-DPS4_KIT_$variant=1" -pthread -O2 -fsanitize=address,undefined -fno-sanitize-recover=all \
        -Wall -Wextra -Werror -Wl,--wrap=socket,--wrap=bind,--wrap=sendto -I. -I../../runtime -I"$tmp" \
        -DBUILD_ID='"HOST"' "$tmp/mock.c" -o "$tmp/check"
    if [[ $variant != QUALIFICATION ]]; then
        (cd "$tmp" && ./check)
        log="$tmp/vd2-199.log"
        test "$(grep -c 'END PASS' "$log")" = 2
        test "$(grep -c 'END FAIL' "$log")" = 4
        if [[ $variant == RELEASE ]]; then
            test "$(grep -c 'PTS_ERROR rc=0 bytes=' "$log")" = 2
            test "$(grep -c 'INVALID_PICTURE ' "$log")" = 1
            if grep -Eq '^A14 |DECODE_US|HASH_US|PROGRESS_US' "$log"; then exit 1; fi
        else
            test "$(grep -c '^A14 ' "$log")" = 1020
            test "$(grep -c 'HASH_US rc=0 bytes=0$' "$log")" = 2
        fi
        mv "$log" "$tmp/$variant.log"
    fi
done
analyser="$PWD/analyse.py"
cd "$tmp"
./check
test "$(grep -c 'END FAIL' vd2-199.log)" = 41
test "$(grep -c 'END PASS' vd2-199.log)" = 9
test "$(grep -c "NET_AUTO PASS" vd2-199.log)" = 48
test "$(grep -c 'PEER_TIMEOUT rc=0xffffffff bytes=2$' vd2-199.log)" = 1
test "$(grep -c 'PEER_OK rc=0 bytes=2$' vd2-199.log)" = 48
test "$(grep -c 'TEST_BIND rc=0xffffffff bytes=13' vd2-199.log)" -ge 2
test "$(grep -c 'TEST_BIND ' vd2-199.log)" = 294
test "$(grep -c 'PORT_WIRE rc=0 bytes=5353$' vd2-199.log)" = 98
test "$(grep -c 'AUTO_PORT rc=0 ' vd2-199.log)" = 98
test "$(grep -c 'MATRIX_INCOMPLETE' vd2-199.log)" = 4
test "$(grep -c 'NATIVE_BIND ' vd2-199.log)" = 288
test "$(grep -c 'POOL_EXHAUSTED ' vd2-199.log)" = 2
test "$(grep -c 'UNKNOWN_FRAME ' vd2-199.log)" = 3
test "$(grep -c 'REOFFERS rc=0 bytes=507$' vd2-199.log)" -ge 2
test "$(grep -c 'NV12_BYTES rc=0 bytes=1586304000$' vd2-199.log)" -ge 9
test "$(grep -c 'PTS_ERROR rc=0 bytes=1922401$' vd2-199.log)" = 1
test "$(grep -c 'PIXEL_MISMATCH rc=0x1fd bytes=' vd2-199.log)" = 1
# Le premier scénario est le témoin positif. Refuser toute perte ou altération.
sed '/ END PASS /q' vd2-199.log > first.log
python3 -B "$analyser" first.log
for mutation in "/ VALIDATED /d" "/ DRAIN_US /s/$/1/" '/^A14 17 /d' '/^A14 18 /s/$/1/' '/ ELAPSED_US /s/$/1/' '/ END PASS /d'; do
    sed "$mutation" first.log > corrupt.log
    if python3 -B "$analyser" corrupt.log >failure.log 2>&1; then
        echo "Journal altéré accepté : $mutation" >&2
        exit 1
    fi
    grep -q 'ValueError:' failure.log
done
