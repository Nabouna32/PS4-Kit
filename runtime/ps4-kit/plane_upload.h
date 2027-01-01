// SPDX-License-Identifier: MIT
#pragma once
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Layout of the visible plane and a possibly padded destination texture.
// This is arithmetic validation, not a proof of the caller's allocation.
// A negative stride starts at the first visible row and walks backwards.
typedef struct {
    size_t pixel_bytes, row_bytes, packed_bytes, right_bytes;
    unsigned right_rows;
    int unpack_pixels;
    int repack;
} Ps4KitPlaneUpload;

static inline unsigned ps4_kit_chroma_extent(unsigned value, unsigned shift)
{
    if (shift >= sizeof(unsigned) * CHAR_BIT) return value != 0;
    const unsigned divisor_mask = (1u << shift) - 1u;
    return (value >> shift) + ((value & divisor_mask) != 0);
}

// If success, plan tells the consumer whether the source must be repacked
// or may be uploaded directly with GL_UNPACK_ROW_LENGTH. No GL call here.
// Result remains intact if geometry/stride cannot be represented.
static inline int ps4_kit_plane_upload_plan(unsigned width, unsigned height,
                                            unsigned texture_width, unsigned texture_height,
                                            int stride, int pixel_bytes, int row_length_available,
                                            Ps4KitPlaneUpload *plan)
{
    if (!plan || !width || !height || !stride || pixel_bytes <= 0 ||
        width > texture_width || height > texture_height ||
        texture_width > INT_MAX || texture_height > INT_MAX)
        return 0;
    const size_t max_offset = (size_t)PTRDIFF_MAX;
    const size_t bytes = (size_t)pixel_bytes;
    if (width > max_offset / bytes) return 0;
    const size_t row = (size_t)width * bytes;
    const uint64_t pitch = stride < 0 ? (uint64_t)-(int64_t)stride : (uint64_t)stride;
    if (pitch < row || height - 1u > (max_offset - row) / pitch ||
        height > max_offset / row)
        return 0;
    const int tight = stride > 0 && pitch == row;
    const int direct = !tight && row_length_available && stride > 0 && stride % pixel_bytes == 0;
    const unsigned right_rows = width < texture_width ? height + (height < texture_height) : 0;
    if (right_rows > max_offset / bytes) return 0;
    const Ps4KitPlaneUpload result = {
        bytes, row, row * height, (size_t)right_rows * bytes, right_rows,
        direct ? stride / pixel_bytes : 0, !tight && !direct
    };
    *plan = result;
    return 1;
}

// Copy the visible rows into a tightly packed destination without reading
// padding. The source allocation and first visible row are explicit, so a
// negative stride cannot read before the provided buffer. No writes on error;
// overlapping source and destination spans (including padding) are rejected.
static inline int ps4_kit_plane_copy_rows(void *destination, size_t destination_bytes,
                                         const void *source, size_t source_bytes,
                                         size_t first_row, int stride,
                                         size_t row_bytes, unsigned rows)
{
    if (!destination || !source || !rows || !stride || !row_bytes ||
        source_bytes > (size_t)PTRDIFF_MAX || destination_bytes > (size_t)PTRDIFF_MAX)
        return 0;
    const size_t pitch = stride < 0 ? (size_t)-(int64_t)stride : (size_t)stride;
    if (row_bytes > pitch || rows > destination_bytes / row_bytes ||
        rows - 1u > (size_t)PTRDIFF_MAX / pitch || first_row > source_bytes)
        return 0;
    const size_t travel = (size_t)(rows - 1u) * pitch;
    if (stride < 0 ? travel > first_row : travel > source_bytes - first_row)
        return 0;
    const size_t low = stride < 0 ? first_row - travel : first_row;
    const size_t high = stride < 0 ? first_row : first_row + travel;
    if (row_bytes > source_bytes - high) return 0;
    const size_t source_span = high - low + row_bytes;
    const size_t packed = (size_t)rows * row_bytes;
    const uintptr_t src = (uintptr_t)source, dst = (uintptr_t)destination;
    if (high + row_bytes - 1 > UINTPTR_MAX - src || packed - 1 > UINTPTR_MAX - dst)
        return 0;
    const uintptr_t start = src + low;
    if (start <= dst ? dst - start < source_span : start - dst < packed)
        return 0;

    const uint8_t *input = (const uint8_t *)source;
    uint8_t *output = (uint8_t *)destination;
    for (unsigned row = 0; row < rows; ++row) {
        const size_t delta = (size_t)row * pitch;
        const size_t offset = stride < 0 ? first_row - delta : first_row + delta;
        memcpy(output + (size_t)row * row_bytes, input + offset, row_bytes);
    }
    return 1;
}

// GL state must not depend on the previously uploaded texture. The RGB
// padding flag is explicit, for source rows that are padded to four bytes.
static inline int ps4_kit_plane_unpack_alignment(unsigned pixel_bytes, int pads_to_four)
{
    if (!pixel_bytes) return 0;
    if (pads_to_four || pixel_bytes % 4u == 0) return 4;
    return pixel_bytes % 2u == 0 ? 2 : 1;
}

#ifdef __cplusplus
namespace ps4kit {

// Scope for the two GLES pixel-unpack states used by plane uploads. The caller
// supplies the ordinary GL functions and knows whether row length is supported
// (GLES 3 or EXT_unpack_subimage). No GL dependency for non-graphics users.
// A current context must remain active until destruction; change these states
// only through this scope (or another nested scope). GL errors are left
// to the renderer; this helper does not consume glGetError.
class GlesUnpackScope {
public:
    using GetInteger = void (*)(unsigned, int *);
    using PixelStore = void (*)(unsigned, int);
    static constexpr unsigned Alignment = 0x0CF5; // GL_UNPACK_ALIGNMENT
    static constexpr unsigned RowLength = 0x0CF2; // GL_UNPACK_ROW_LENGTH[_EXT]

    GlesUnpackScope(GetInteger get, PixelStore store, bool rowLengthAvailable,
                    int alignment, int rowLength) noexcept
        : store_(store), rowLengthAvailable_(rowLengthAvailable)
    {
        if (!get || !store_ || !validValues(alignment,rowLength)) return;
        get(Alignment,&originalAlignment_);
        if (rowLengthAvailable_) {
            originalRowLength_=-1;
            get(RowLength,&originalRowLength_);
        }
        if (!validValues(originalAlignment_,originalRowLength_)) return;
        alignment_=originalAlignment_;
        rowLength_=originalRowLength_;
        valid_=true;
        set(alignment,rowLength);
    }

    GlesUnpackScope(const GlesUnpackScope &) = delete;
    GlesUnpackScope &operator=(const GlesUnpackScope &) = delete;
    GlesUnpackScope(GlesUnpackScope &&) = delete;
    GlesUnpackScope &operator=(GlesUnpackScope &&) = delete;

    ~GlesUnpackScope() noexcept
    {
        if (valid_) set(originalAlignment_,originalRowLength_);
    }

    explicit operator bool() const noexcept { return valid_; }

    // Change the layout during the same scope (e.g. tightly packed edge
    // texels after a strided plane), without another driver state query.
    bool set(int alignment, int rowLength) noexcept
    {
        if (!valid_ || !validValues(alignment,rowLength)) return false;
        if (rowLengthAvailable_ && rowLength_!=rowLength) {
            store_(RowLength,rowLength);
            rowLength_=rowLength;
        }
        if (alignment_!=alignment) {
            store_(Alignment,alignment);
            alignment_=alignment;
        }
        return true;
    }

private:
    bool validValues(int alignment, int rowLength) const noexcept
    {
        return (alignment==1 || alignment==2 || alignment==4 || alignment==8) &&
               rowLength>=0 && (rowLengthAvailable_ || rowLength==0);
    }
    PixelStore store_;
    bool rowLengthAvailable_;
    bool valid_=false;
    int originalAlignment_=-1, originalRowLength_=0;
    int alignment_=0, rowLength_=0;
};

} // namespace ps4kit
#endif
