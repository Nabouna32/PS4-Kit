// SPDX-License-Identifier: MIT
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <ps4-kit/plane_upload.h>

int main(void)
{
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
