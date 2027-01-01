// SPDX-License-Identifier: MIT
#include <ps4-kit/memory.h>
#include <assert.h>
#include <stdio.h>

static const uint64_t page = PS4_KIT_DIRECT_ALIGNMENT;
typedef struct { int scenario; unsigned calls; uint64_t available; int rc; } Fixture;

static int direct_read(void *context, int64_t begin, int64_t end,
                       size_t alignment, int64_t *base, uint64_t *length)
{
    Fixture *f = (Fixture *)context;
    ++f->calls;
    assert(begin >= 0 && end > begin && alignment == page);
    switch (f->scenario) {
    case 1: *base = begin; *length = (uint64_t)(end-begin); return 0;
    case 2: return (int32_t)UINT32_C(0x8002000c);
    case 3: *length = 0; return 0;
    case 4: *base = -1; *length = page; return 0;
    case 5: *base = end; *length = page; return 0;
    case 6: *base = begin; *length = (uint64_t)(end-begin) + page; return 0;
    case 7: *base = begin + 1; *length = page; return 0;
    case 8: *base = begin; *length = page + 1; return 0;
    case 9: return -17;
    case 10: *base = begin; *length = page; return 0; // query budget
    case 11: *base = begin + (int64_t)page; *length = page; return 0; // pending budget
    default: break;
    }
    // Fragmented synthetic pool: first maximal intersecting run, not necessarily
    // the largest globally. Regions and all endpoints are page aligned.
    const int64_t starts[] = {(int64_t)page, 4*(int64_t)page, 8*(int64_t)page};
    const int64_t ends[] = {2*(int64_t)page, 7*(int64_t)page, 10*(int64_t)page};
    for (unsigned i=0; i<3; ++i) {
        const int64_t lo = begin > starts[i] ? begin : starts[i];
        const int64_t hi = end < ends[i] ? end : ends[i];
        if (hi > lo) { *base=lo; *length=(uint64_t)(hi-lo); return 0; }
    }
    return (int32_t)UINT32_C(0x8002000c);
}

static int flexible_read(void *context, uint64_t *available)
{
    Fixture *f = (Fixture *)context;
    ++f->calls;
    *available = f->available;
    return f->rc;
}

static int same(const Ps4KitDirectMemory *a, const Ps4KitDirectMemory *b)
{
    return a->total_bytes == b->total_bytes && a->free_bytes == b->free_bytes &&
           a->largest_free_bytes == b->largest_free_bytes;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
#ifdef __ORBIS__
    // Link-only witness for native capacity paths, never executed by CI.
    if (argc == 2) {
        Ps4KitDirectMemory d; Ps4KitMemoryStatus s; uint64_t f;
        return ps4_kit_direct_memory(&d, &s) || ps4_kit_flexible_memory(&f, &s) ||
               ps4_kit_main_heap_capacity() == 0;
    }
#endif
    Fixture f = {0, 0, 0, 0};
    Ps4KitDirectMemory result;
    Ps4KitMemoryStatus status;
    assert(!ps4_kit_direct_memory_with(10*page, direct_read, &f, &result, &status));
    assert(result.total_bytes == 10*page && result.free_bytes == 6*page &&
           result.largest_free_bytes == 3*page);
    assert(status.native_rc == 0 && status.validation_error == 0 &&
           status.queries == f.calls && status.empty_ranges == 3);
    for (int scenario=1; scenario<=3; ++scenario) {
        f.scenario=scenario; f.calls=0;
        assert(!ps4_kit_direct_memory_with(10*page, direct_read, &f, &result, &status));
        assert(result.total_bytes == 10*page);
        assert(result.free_bytes == (scenario==1 ? 10*page : 0));
        assert(result.largest_free_bytes == result.free_bytes && status.queries == 1);
    }
    result.total_bytes=123; result.free_bytes=45; result.largest_free_bytes=12;
    const Ps4KitDirectMemory prior=result;
    for (int scenario=4; scenario<=11; ++scenario) {
        f.scenario=scenario; f.calls=0;
        const int rc=ps4_kit_direct_memory_with(scenario>=10?300*page:10*page, direct_read, &f, &result, &status);
        assert(rc==(scenario==9 ? EIO : scenario>=10 ? EOVERFLOW : EINVAL));
        assert(same(&prior, &result) && status.queries==f.calls);
        if (scenario==9) assert(status.native_rc==-17 && !status.validation_error);
        else assert(status.validation_error==rc && status.native_rc==0);
        if (scenario==10) assert(status.queries==PS4_KIT_DIRECT_MAX_QUERIES);
        if (scenario==11) assert(status.queries<=PS4_KIT_DIRECT_MAX_PENDING);
    }
    const unsigned before=f.calls;
    const uint64_t bad_totals[]={0, page+1, UINT64_MAX, (uint64_t)INT64_MAX+1};
    for (unsigned i=0; i<sizeof(bad_totals)/sizeof(*bad_totals); ++i) {
        assert(ps4_kit_direct_memory_with(bad_totals[i], direct_read, &f, &result, &status)==EINVAL);
        assert(same(&prior,&result) && status.queries==0);
    }
    assert(ps4_kit_direct_memory_with(10*page, NULL, &f, &result, NULL)==EINVAL);
    assert(ps4_kit_direct_memory_with(10*page, direct_read, &f, NULL, NULL)==EINVAL);
    assert(f.calls==before);
    uint64_t available=77;
    assert(!ps4_kit_flexible_memory_with(flexible_read,&f,&available,&status));
    assert(!available && status.queries==1 && !status.native_rc);
    f.available=3*page;
    assert(!ps4_kit_flexible_memory_with(flexible_read,&f,&available,NULL) && available==3*page);
    f.rc=-8; f.available=0;
    assert(ps4_kit_flexible_memory_with(flexible_read,&f,&available,&status)==EIO);
    assert(available==3*page && status.native_rc==-8);
    assert(ps4_kit_flexible_memory_with(NULL,&f,&available,&status)==EINVAL && status.queries==0);
    assert(ps4_kit_flexible_memory_with(flexible_read,&f,NULL,&status)==EINVAL);
    puts("PASS direct segmented memory, limits and flexible reported availability");
    return 0;
}
