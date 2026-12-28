// SPDX-License-Identifier: MIT
#pragma once
#include "videodec2.h"
#include <sys/types.h>

extern "C" {
size_t sceKernelGetDirectMemorySize(void);
int sceKernelAllocateDirectMemory(off_t, off_t, size_t, size_t, int, off_t*);
int sceKernelMapDirectMemory(void**, size_t, int, int, off_t, size_t);
int sceKernelMapNamedFlexibleMemory(void**, size_t, int, int, const char*);
int sceKernelMunmap(void*, size_t);
int sceKernelReleaseDirectMemory(off_t, size_t);
}

namespace ps4kit {
// Module chargé par l'application. Une instance par séquence, sans partage de thread.
class AvcSession final {
    static constexpr size_t page = 16384;
    static constexpr size_t mib = 1024 * 1024;
    struct Block {
        void* base{};
        off_t offset{-1};
        size_t bytes{};
    };
    Block blocks[6]{};
    size_t cursor{};
    void* queue{};
    void* decoder{};
    size_t frame{};
    bool used{}, uncertain{};

    static size_t roundPage(size_t n) { return (n + page - 1) & ~(page - 1); }

    bool allocate(Block& b, size_t n, int kind) {
        if (!n) return true;
        b.bytes = roundPage(n);
        void* ptr = nullptr;
        if (!kind) {
            if (sceKernelMapNamedFlexibleMemory(&ptr, b.bytes, 3, 0, "KitAvc")) return false;
        } else {
            const size_t limit = sceKernelGetDirectMemorySize();
            off_t offset = -1;
            if (limit > INT64_MAX || limit < b.bytes ||
                sceKernelAllocateDirectMemory(0, limit, b.bytes, page, kind == 1 ? 3 : 0, &offset))
                return false;
            if (offset < 0 || offset % page || size_t(offset) > limit - b.bytes) {
                uncertain = true;
                return false;
            }
            b.offset = offset;
            if (sceKernelMapDirectMemory(&ptr, b.bytes, kind == 1 ? 0x32 : 0x33, 0, offset, page))
                return false;
        }
        if (!ptr || uintptr_t(ptr) % page) {
            uncertain = true;
            return false;
        }
        b.base = ptr;
        return true;
    }

    bool create(int width, int height) {
        if (width <= 0 || height <= 0 || width > 1920 || height > 1080 ||
            (width & 15) || (height & 1)) return false;
        Ps4KitVd2ComputeInfo compute{sizeof(compute), 0, nullptr};
        if (sceVideodec2QueryComputeMemoryInfo(&compute) || compute.size != sizeof(compute) ||
            compute.address || !compute.bytes || compute.bytes > 16 * mib ||
            !allocate(blocks[0], compute.bytes, 2)) return false;
        compute.address = blocks[0].base;
        compute.bytes = blocks[0].bytes;
        Ps4KitVd2QueueConfig qc{};
        qc.size = sizeof(qc);
        int rc = sceVideodec2AllocateComputeQueue(&qc, &compute, &queue);
        uncertain = (rc == 0) != (queue != nullptr);
        if (rc || uncertain) return false;

        Ps4KitVd2DecoderConfig cfg{};
        cfg.size = sizeof(cfg);
        cfg.resource = cfg.depth = cfg.progressive = 1;
        cfg.codec = PS4_KIT_VD2_AVC;
        cfg.profile = 100;
        cfg.level = 51;
        cfg.width = width;
        cfg.height = height;
        cfg.references = 4;
        cfg.queue = queue;
        cfg.affinity = 0x3f;
        cfg.priority = 490;
        Ps4KitVd2DecoderMemory m{};
        m.size = sizeof(m);
        if (sceVideodec2QueryDecoderMemoryInfo(&cfg, &m) || m.size != sizeof(m) ||
            m.cpu || m.gpu || m.shared || !m.alignment || m.alignment > page ||
            (m.alignment & (m.alignment - 1)) || m.frame > 8 * mib ||
            m.frame < size_t(width) * ((height + 15) & ~15) * 3 / 2 ||
            m.cpu_bytes > 64 * mib || m.gpu_bytes > 64 * mib || m.shared_bytes > 64 * mib)
            return false;
        frame = m.frame;
        if (!allocate(blocks[1], m.cpu_bytes, 0) || !allocate(blocks[2], m.gpu_bytes, 1) ||
            !allocate(blocks[3], m.shared_bytes, 2) || !allocate(blocks[4], 4 * spacing(), 2))
            return false;
        m.cpu = blocks[1].base;
        m.cpu_bytes = blocks[1].bytes;
        m.gpu = blocks[2].base;
        m.gpu_bytes = blocks[2].bytes;
        m.shared = blocks[3].base;
        m.shared_bytes = blocks[3].bytes;
        rc = sceVideodec2CreateDecoder(&cfg, &m, &decoder);
        uncertain = (rc == 0) != (decoder != nullptr);
        return !rc && !uncertain;
    }

public:
    // Réservé aux plages dédiées et alignées sur des lignes entières.
    static bool sync(void* base, size_t bytes) {
        if (!base || !bytes || (uintptr_t(base) & 63) || (bytes & 63)) return false;
        __asm__ volatile("mfence" ::: "memory");
        for (size_t i = 0; i < bytes; i += 64)
            __asm__ volatile("clflush (%0)" :: "r"(static_cast<char*>(base) + i) : "memory");
        __asm__ volatile("mfence" ::: "memory");
        return true;
    }

    AvcSession() = default;
    AvcSession(const AvcSession&) = delete;
    AvcSession& operator=(const AvcSession&) = delete;
    ~AvcSession() { (void)close(); }

    bool open(int width, int height, size_t inputBytes = 0) {
        if (used) return false;
        used = true;
        if (inputBytes <= 32 * mib && inputBytes % page == 0 &&
            create(width, height) && allocate(blocks[5], inputBytes, 2)) return true;
        (void)close();
        return false;
    }

    // Aucun recyclage avant close(), même après retour de la surface associée.
    size_t remaining() const { return handle() ? blocks[5].bytes - cursor : 0; }

    [[nodiscard]] bool stage(const void* source, size_t bytes, uint64_t pts, uint64_t dts,
                             uint64_t tag, Ps4KitVd2Input& unit) {
        if (!source || !bytes || remaining() <= 64 || bytes > remaining() - 64)
            return false;
        const size_t extent = roundPage(bytes + 64);
        auto* dst = static_cast<uint8_t*>(blocks[5].base) + cursor;
        memmove(dst, source, bytes);
        memset(dst + bytes, 0, extent - bytes);
        if (!sync(dst, extent)) return false;
        unit = {sizeof(unit), dst, bytes, pts, dts, tag};
        cursor += extent;
        return true;
    }

    // Échec irréversible : conserver les dépendances potentiellement en vol.
    [[nodiscard]] bool close() {
        if (uncertain) return false;
        uncertain = true;
        if (decoder && sceVideodec2DeleteDecoder(decoder)) return false;
        decoder = nullptr;
        if (queue && sceVideodec2ReleaseComputeQueue(queue)) return false;
        queue = nullptr;
        for (int i = 5; i >= 0; --i) {
            auto& b = blocks[i];
            if (b.base && sceKernelMunmap(b.base, b.bytes)) return false;
            if (b.offset >= 0 && sceKernelReleaseDirectMemory(b.offset, b.bytes)) return false;
            b = {};
        }
        frame = 0;
        uncertain = false;
        return true;
    }

    void* handle() const { return uncertain ? nullptr : decoder; }
    uint8_t* surfaces() const { return handle() ? static_cast<uint8_t*>(blocks[4].base) : nullptr; }
    size_t capacity() const { return frame; }
    size_t spacing() const { return roundPage(frame); }
};
}
