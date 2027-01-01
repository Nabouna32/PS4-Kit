// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __ORBIS__
#include <orbis/libkernel.h>
#endif

enum {
    PS4_KIT_DIRECT_ALIGNMENT = 16384,
    PS4_KIT_DIRECT_MAX_QUERIES = 256,
    PS4_KIT_DIRECT_MAX_PENDING = 64
};

typedef struct {
    uint64_t total_bytes;           // title's direct pool size, not physical system RAM
    uint64_t free_bytes;            // sum of disjoint free ranges at query time
    uint64_t largest_free_bytes;
} Ps4KitDirectMemory;

typedef struct {
    int native_rc;                  // unexpected provider status
    int validation_error;           // portable positive errno
    unsigned queries;
    unsigned empty_ranges;          // successful empty or native ENOMEM
} Ps4KitMemoryStatus;

typedef int (*Ps4KitDirectRead)(void *context, int64_t begin, int64_t end,
                                size_t alignment, int64_t *base, uint64_t *length);
typedef int (*Ps4KitFlexibleRead)(void *context, uint64_t *available);

// Bounded partitioning of the title pool. The provider reports a maximal free
// range inside the requested interval, or no space; it need not be the largest
// globally. No allocation or contents access. This is not an atomic snapshot.
// On any mandatory failure, *out remains unchanged; do not publish partial sums.
static inline int ps4_kit_direct_memory_with(uint64_t total, Ps4KitDirectRead read,
                                             void *context, Ps4KitDirectMemory *out,
                                             Ps4KitMemoryStatus *status)
{
    Ps4KitMemoryStatus s = {0, 0, 0, 0};
    if (!read || !out || !total || total > INT64_MAX || total % PS4_KIT_DIRECT_ALIGNMENT) {
        s.validation_error = EINVAL;
        if (status) *status = s;
        return EINVAL;
    }
    Ps4KitDirectMemory result = {total, 0, 0};
    struct Ps4KitRange { uint64_t begin, end; };
    struct Ps4KitRange pending[PS4_KIT_DIRECT_MAX_PENDING];
    pending[0].begin = 0;
    pending[0].end = total;
    size_t count = 1;
    while (count && s.queries < PS4_KIT_DIRECT_MAX_QUERIES) {
        const struct Ps4KitRange range = pending[--count];
        int64_t base = 0;
        uint64_t length = 0;
        ++s.queries;
        const int rc = read(context, (int64_t)range.begin, (int64_t)range.end,
                            PS4_KIT_DIRECT_ALIGNMENT, &base, &length);
        if ((uint32_t)rc == UINT32_C(0x8002000c) || (!rc && !length)) {
            ++s.empty_ranges;
            continue;
        }
        if (rc) {
            s.native_rc = rc;
            if (status) *status = s;
            return EIO;
        }
        const uint64_t start = (uint64_t)base;
        if (base < 0 || start < range.begin || start >= range.end ||
            length > range.end - start || start % PS4_KIT_DIRECT_ALIGNMENT ||
            length % PS4_KIT_DIRECT_ALIGNMENT || length > total - result.free_bytes) {
            s.validation_error = EINVAL;
            if (status) *status = s;
            return EINVAL;
        }
        const uint64_t end = start + length;
        const size_t subdivisions = (size_t)(start > range.begin) + (size_t)(end < range.end);
        if (subdivisions > PS4_KIT_DIRECT_MAX_PENDING - count) {
            s.validation_error = EOVERFLOW;
            if (status) *status = s;
            return EOVERFLOW;
        }
        result.free_bytes += length;
        if (length > result.largest_free_bytes) result.largest_free_bytes = length;
        if (start > range.begin) {
            pending[count].begin = range.begin;
            pending[count++].end = start;
        }
        if (end < range.end) {
            pending[count].begin = end;
            pending[count++].end = range.end;
        }
    }
    if (count) {
        s.validation_error = EOVERFLOW;
        if (status) *status = s;
        return EOVERFLOW;
    }
    *out = result;
    if (status) *status = s;
    return 0;
}

// Flexible memory exposes the reported available amount, not a total or
// percentage. Zero available is valid only on native success.
static inline int ps4_kit_flexible_memory_with(Ps4KitFlexibleRead read, void *context,
                                               uint64_t *available, Ps4KitMemoryStatus *status)
{
    Ps4KitMemoryStatus s = {0, 0, 0, 0};
    if (!read || !available) {
        s.validation_error = EINVAL;
        if (status) *status = s;
        return EINVAL;
    }
    uint64_t value = 0;
    s.queries = 1;
    s.native_rc = read(context, &value);
    if (status) *status = s;
    if (s.native_rc) return EIO;
    *available = value;
    return 0;
}

#ifdef __ORBIS__
// Capacity of the main allocator heap actually established by the Kit.
// This is neither physical RAM nor free memory, nor the direct/GPU pool.
// Zero means the allocator could not report a capacity. Call during ordinary
// application work; no change of allocation policy is requested here.
#ifdef __cplusplus
extern "C" {
#endif
size_t ps4rt_heap_size(void);
#ifdef __cplusplus
}
#endif
static inline size_t ps4_kit_main_heap_capacity(void)
{
    return ps4rt_heap_size();
}

static inline int ps4_kit_direct_native_read(void *context, int64_t begin, int64_t end,
                                             size_t alignment, int64_t *base, uint64_t *length)
{
    (void)context;
    if (!base || !length || begin < 0 || end <= begin || !alignment) return EINVAL;
#if defined(__cplusplus)
    static_assert(sizeof(off_t) == 8 && sizeof(size_t) == 8);
#else
    _Static_assert(sizeof(off_t) == 8 && sizeof(size_t) == 8, "Unexpected memory ABI");
#endif
    off_t native_base = 0;
    size_t native_length = 0;
    const int rc = sceKernelAvailableDirectMemorySize((off_t)begin, (off_t)end, alignment,
                                                       &native_base, &native_length);
    if (!rc) {
        *base = (int64_t)native_base;
        *length = (uint64_t)native_length;
    }
    return rc;
}

static inline int ps4_kit_direct_memory(Ps4KitDirectMemory *out, Ps4KitMemoryStatus *status)
{
    if (!out) return ps4_kit_direct_memory_with(0, ps4_kit_direct_native_read, NULL, out, status);
    return ps4_kit_direct_memory_with((uint64_t)sceKernelGetDirectMemorySize(),
                                      ps4_kit_direct_native_read, NULL, out, status);
}

static inline int ps4_kit_flexible_native_read(void *context, uint64_t *available)
{
    (void)context;
    if (!available) return EINVAL;
    size_t value = 0;
    const int rc = sceKernelAvailableFlexibleMemorySize(&value);
    if (!rc) *available = (uint64_t)value;
    return rc;
}

static inline int ps4_kit_flexible_memory(uint64_t *available, Ps4KitMemoryStatus *status)
{
    return ps4_kit_flexible_memory_with(ps4_kit_flexible_native_read, NULL, available, status);
}
#endif
