// SPDX-License-Identifier: MIT
#include <ps4-kit/avc_session.hpp>
#ifdef __ORBIS__
#include <orbis/libkernel.h>
int main() {
    ps4kit::AvcSession session;
    return session.open(1920, 1080) && session.close() ? 0 : 1;
}
#else
#include <cassert>
alignas(16384) static unsigned char inputs[32768];
static int calls, fault, direct, maps, queues, decoders;
static bool fail() { return ++calls == fault; }
static void* pointer(int n) { return reinterpret_cast<void*>(uintptr_t(n) * 16384); }
extern "C" {
size_t sceKernelGetDirectMemorySize() { return 1 << 28; }
int sceKernelAllocateDirectMemory(off_t, off_t, size_t, size_t, int, off_t* off) {
    if (fail()) return -1;
    *off = 16384 * ++direct;
    return 0;
}
int sceKernelMapDirectMemory(void** p, size_t, int, int, off_t, size_t) {
    if (fail()) return -1;
    ++maps;
    *p = maps == 6 ? inputs : pointer(maps);
    return 0;
}
int sceKernelMapNamedFlexibleMemory(void** p, size_t n, int, int, const char*) {
    return sceKernelMapDirectMemory(p, n, 0, 0, 0, 0);
}
int sceKernelMunmap(void*, size_t) {
    assert(!queues && !decoders && maps > 0);
    if (fail()) return -1;
    --maps;
    return 0;
}
int sceKernelReleaseDirectMemory(off_t, size_t) {
    assert(!queues && !decoders && direct > 0);
    if (fail()) return -1;
    --direct;
    return 0;
}
int sceVideodec2QueryComputeMemoryInfo(Ps4KitVd2ComputeInfo* c) {
    c->bytes = 100;
    return fail();
}
int sceVideodec2AllocateComputeQueue(const Ps4KitVd2QueueConfig*, const Ps4KitVd2ComputeInfo* c,
                                    void** q) {
    assert(c->bytes == 16384 && c->address);
    if (fail()) return -1;
    *q = pointer(++queues);
    return 0;
}
int sceVideodec2ReleaseComputeQueue(void*) {
    assert(!decoders && queues == 1);
    if (fail()) return -1;
    --queues;
    return 0;
}
int sceVideodec2QueryDecoderMemoryInfo(const Ps4KitVd2DecoderConfig* c, Ps4KitVd2DecoderMemory* m) {
    assert(c->queue && c->width == 1920 && c->height == 1080);
    m->alignment = 256;
    m->frame = fault == -1 ? 1 : 3133440;
    m->cpu_bytes = m->gpu_bytes = m->shared_bytes = 99;
    return fail();
}
int sceVideodec2CreateDecoder(const Ps4KitVd2DecoderConfig*, const Ps4KitVd2DecoderMemory* m,
                             void** p) {
    assert(m->cpu && m->gpu && m->shared);
    if (fail()) return -1;
    *p = pointer(++decoders);
    return fault == -2;
}
int sceVideodec2DeleteDecoder(void*) {
    assert(queues && decoders && maps >= 5);
    if (fail()) return -1;
    --decoders;
    return 0;
}
}
int main() {
    alignas(64) char lines[128]{};
    assert(ps4kit::AvcSession::sync(lines, sizeof(lines)));
    assert(!ps4kit::AvcSession::sync(lines + 1, 64));
    assert(!ps4kit::AvcSession::sync(lines, 63));
    int total = 0, opening = 0;
    for (fault = 0; fault <= total; ++fault) {
        calls = maps = direct = queues = decoders = 0;
        {
            ps4kit::AvcSession s;
            bool ok = s.open(1920, 1080, sizeof(inputs));
            if (!fault) opening = calls;
            assert(ok == (!fault || fault > opening));
            assert(!s.open(1920, 1080));
            if (ok) assert(s.handle() && s.surfaces() && s.capacity() == 3133440);
            if (ok) {
                unsigned char packet[16320]{42};
                Ps4KitVd2Input unit{};
                memset(inputs, 0xaa, sizeof(inputs));
                assert(!s.stage(nullptr, 1, 0, 0, 0, unit));
                assert(!s.stage(packet, SIZE_MAX, 0, 0, 0, unit));
                assert(s.stage(packet, 1, 100, 99, 7, unit));
                assert(unit.data == inputs && unit.pts == 100 && unit.dts == 99 && unit.tag == 7);
                assert(s.remaining() == 16384 && inputs[1] == 0 && inputs[16383] == 0);
                packet[0] = 17;
                assert(!s.stage(packet, sizeof(packet)+1, 0, 0, 0, unit));
                assert(unit.data == inputs && unit.bytes == 1);
                assert(s.stage(packet, sizeof(packet), 0, 0, 0, unit));
                assert(inputs[0] == 42 && inputs[16384] == 17 && inputs[32767] == 0);
                assert(!s.remaining() && !s.stage(packet, 1, 0, 0, 0, unit));
            }
            assert(s.close() == (fault <= opening));
            assert(!s.handle() && !s.surfaces());
            if (!fault) total = calls;
        }
        if (fault <= opening) assert(!maps && !direct && !queues && !decoders);
        else assert(calls == fault);
    }
    calls = maps = direct = queues = decoders = 0;
    fault = -1;
    ps4kit::AvcSession small;
    assert(!small.open(1920, 1080) && small.close() && !maps && !direct);
    fault = -2;
    ps4kit::AvcSession ambiguous;
    assert(!ambiguous.open(1920, 1080) && !ambiguous.close() && queues && decoders && maps >= 5);
}
#endif
