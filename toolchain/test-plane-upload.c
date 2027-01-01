// SPDX-License-Identifier: MIT
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <ps4-kit/plane_upload.h>

#ifdef __cplusplus
#include <type_traits>
using ps4kit::GlesUnpackScope;
static int alignment=8, length=17, reads, writes;
static bool rowLengthAvailable=true;
static void getInteger(unsigned key,int *value)
{
    ++reads;
    if (key==GlesUnpackScope::Alignment) *value=alignment;
    else {
        assert(key==GlesUnpackScope::RowLength && rowLengthAvailable);
        *value=length;
    }
}
static void pixelStore(unsigned key,int value)
{
    ++writes;
    if (key==GlesUnpackScope::Alignment) alignment=value;
    else {
        assert(key==GlesUnpackScope::RowLength && rowLengthAvailable);
        length=value;
    }
}
static void unpackScopeTests()
{
    static_assert(!std::is_copy_constructible_v<GlesUnpackScope>);
    static_assert(!std::is_move_constructible_v<GlesUnpackScope>);
    {
        GlesUnpackScope outer(getInteger,pixelStore,true,4,9);
        assert(outer && alignment==4 && length==9 && reads==2 && writes==2);
        {
            GlesUnpackScope inner(getInteger,pixelStore,true,1,0);
            assert(inner && alignment==1 && length==0);
            assert(!inner.set(3,5) && !inner.set(2,-1));
            assert(alignment==1 && length==0);
        }
        assert(alignment==4 && length==9 && reads==4 && writes==6);
        assert(outer.set(4,0));
        assert(alignment==4 && length==0 && reads==4 && writes==7);
        assert(outer.set(4,0) && writes==7);
    }
    assert(alignment==8 && length==17 && writes==9);
    auto earlyReturn=[] {
        GlesUnpackScope scope(getInteger,pixelStore,true,1,0);
        return static_cast<bool>(scope);
    };
    assert(earlyReturn() && alignment==8 && length==17);
    rowLengthAvailable=false;
    const int oldReads=reads, oldWrites=writes;
    {
        GlesUnpackScope scope(getInteger,pixelStore,false,2,0);
        assert(scope && alignment==2 && length==17);
        assert(!scope.set(2,1) && alignment==2 && length==17);
    }
    assert(alignment==8 && length==17 && reads==oldReads+1 && writes==oldWrites+2);
    const int finalReads=reads, finalWrites=writes;
    {
        GlesUnpackScope invalid(getInteger,pixelStore,false,2,1);
        GlesUnpackScope invalidAlignment(getInteger,pixelStore,false,3,0);
        GlesUnpackScope missing(nullptr,pixelStore,false,1,0);
        assert(!invalid && !invalidAlignment && !missing && !invalid.set(1,0));
    }
    assert(finalReads==reads && finalWrites==writes);
    alignment=0;
    {
        GlesUnpackScope badContext(getInteger,pixelStore,false,1,0);
        assert(!badContext && alignment==0);
    }
    assert(writes==finalWrites);
}
#endif

int main(void)
{
#ifdef __cplusplus
    unpackScopeTests();
#endif
    Ps4KitPlaneUpload result = {0, 0, 0, 0, 0, 0, 0};
    assert(ps4_kit_chroma_extent(5, 1) == 3);
    assert(ps4_kit_chroma_extent(UINT_MAX, 1) == UINT_MAX / 2 + 1);
    assert(ps4_kit_chroma_extent(17, UINT_MAX) == 1);
    assert(ps4_kit_chroma_extent(0, 32) == 0);
    assert(ps4_kit_plane_upload_plan(3, 5, 4, 8, 12, 4, 1, &result));
    assert(result.row_bytes == 12 && result.packed_bytes == 60 &&
           result.right_rows == 6 && result.right_bytes == 24 &&
           !result.repack && !result.unpack_pixels);
    assert(ps4_kit_plane_upload_plan(3, 5, 4, 8, 16, 4, 1, &result));
    assert(!result.repack && result.unpack_pixels == 4);
    assert(ps4_kit_plane_upload_plan(3, 5, 4, 8, 16, 4, 0, &result));
    assert(result.repack && !result.unpack_pixels);
    assert(ps4_kit_plane_upload_plan(3, 5, 4, 8, -16, 4, 1, &result));
    assert(result.repack && !result.unpack_pixels);
    assert(ps4_kit_plane_upload_plan(3, 5, 5, 5, 13, 4, 1, &result));
    assert(result.repack && result.right_rows == 5 && result.right_bytes == 20);
    assert(ps4_kit_plane_upload_plan(3, 5, 3, 5, 12, 4, 1, &result));
    assert(!result.right_rows && !result.right_bytes);
    const Ps4KitPlaneUpload saved = result;
    assert(!ps4_kit_plane_upload_plan(0, 5, 3, 5, 12, 4, 1, &result));
    assert(!ps4_kit_plane_upload_plan(3, 5, 2, 5, 12, 4, 1, &result));
    assert(!ps4_kit_plane_upload_plan(3, 5, 3, 4, 12, 4, 1, &result));
    assert(!ps4_kit_plane_upload_plan(3, 5, 3, 5, 0, 4, 1, &result));
    assert(!ps4_kit_plane_upload_plan(3, 5, 3, 5, -11, 4, 1, &result));
    assert(!ps4_kit_plane_upload_plan(UINT_MAX, 5, UINT_MAX, 5, INT_MAX, 1, 0, &result));
    assert(!ps4_kit_plane_upload_plan(3, 5, 3, 5, INT_MIN, 0, 1, &result));
    assert(result.pixel_bytes == saved.pixel_bytes && result.row_bytes == saved.row_bytes &&
           result.packed_bytes == saved.packed_bytes && result.right_bytes == saved.right_bytes &&
           result.right_rows == saved.right_rows && result.unpack_pixels == saved.unpack_pixels &&
           result.repack == saved.repack);
    assert(ps4_kit_plane_unpack_alignment(0, 0) == 0);
    assert(ps4_kit_plane_unpack_alignment(3, 0) == 1);
    assert(ps4_kit_plane_unpack_alignment(3, 1) == 4);
    assert(ps4_kit_plane_unpack_alignment(2, 0) == 2);
    assert(ps4_kit_plane_unpack_alignment(4, 0) == 4);
    // Three visible rows of four bytes, with padding and nonzero origin.
    uint8_t source[20] = {99, 1, 2, 3, 4, 99, 99, 5, 6, 7, 8, 99, 99, 9, 10, 11, 12, 99, 99, 99};
    const uint8_t forward[12] = {1,2,3,4,5,6,7,8,9,10,11,12};
    const uint8_t backward[12] = {9,10,11,12,5,6,7,8,1,2,3,4};
    uint8_t target[16];
    memset(target, 42, sizeof(target));
    assert(ps4_kit_plane_copy_rows(target, sizeof(target), source, sizeof(source), 1, 6, 4, 3));
    assert(!memcmp(target, forward, sizeof(forward)));
    assert(target[12] == 42 && target[15] == 42);
    assert(ps4_kit_plane_copy_rows(target, sizeof(target), source, 17, 13, -6, 4, 3));
    assert(!memcmp(target, backward, sizeof(backward)));
    // A truncated last row, underflow, short target, overlap and invalid pitch
    // are all rejected before any bytes are written.
    assert(!ps4_kit_plane_copy_rows(target, sizeof(target), source, 16, 1, 6, 4, 3));
    assert(!ps4_kit_plane_copy_rows(target, sizeof(target), source, sizeof(source), 11, -6, 4, 3));
    assert(!ps4_kit_plane_copy_rows(target, 11, source, sizeof(source), 1, 6, 4, 3));
    assert(!ps4_kit_plane_copy_rows(target, sizeof(target), source, sizeof(source), 1, 3, 4, 3));
    assert(!ps4_kit_plane_copy_rows(source + 7, 12, source, sizeof(source), 1, 6, 4, 3));
    assert(!ps4_kit_plane_copy_rows(target, sizeof(target), source, sizeof(source), SIZE_MAX, 6, 4, 3));
    assert(!ps4_kit_plane_copy_rows(target, sizeof(target), source, sizeof(source), 1, INT_MIN, 4, UINT_MAX));
    assert(!memcmp(target, backward, sizeof(backward)));
    assert(!memcmp(source + 1, forward, 4) && source[5] == 99);
    return 0;
}
