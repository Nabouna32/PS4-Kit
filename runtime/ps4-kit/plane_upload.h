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

// Internal arithmetic span: low and end include any gaps between visible
// rows (but not padding after the final row). No pointer dereference here.
typedef struct {
    size_t pitch, low, end;
} Ps4KitPlaneRows;

static inline int ps4_kit_plane_row_span(size_t capacity, size_t first_row,
                                         ptrdiff_t stride, size_t row_bytes,
                                         unsigned rows, Ps4KitPlaneRows *span)
{
    if (!span || !rows || !stride || !row_bytes || first_row > capacity ||
        capacity > (size_t)PTRDIFF_MAX)
        return 0;
    // -(PTRDIFF_MIN) would overflow; its magnitude is representable in size_t.
    const size_t pitch = stride < 0 ? (size_t)-(stride + 1) + 1u : (size_t)stride;
    if (row_bytes > pitch || rows - 1u > (size_t)PTRDIFF_MAX / pitch)
        return 0;
    const size_t travel = (size_t)(rows - 1u) * pitch;
    if (stride < 0 ? travel > first_row : travel > capacity - first_row)
        return 0;
    const size_t low = stride < 0 ? first_row - travel : first_row;
    const size_t high = stride < 0 ? first_row : first_row + travel;
    if (row_bytes > capacity - high) return 0;
    const Ps4KitPlaneRows result = {pitch, low, high + row_bytes};
    *span = result;
    return 1;
}

// Copy visible rows from and into independently strided allocations. Bases,
// capacities and offsets of the first logical rows are explicit. Source and
// destination may each have a positive or negative stride; row padding is
// neither read nor overwritten. Overlapping spans including intervening
// padding are rejected before any write. The caller must supply real
// allocation capacities (not inferred from an unknown pointer).
static inline int ps4_kit_plane_copy_rows_strided(
    void *destination, size_t destination_bytes, size_t destination_first,
    ptrdiff_t destination_stride, const void *source, size_t source_bytes,
    size_t source_first, ptrdiff_t source_stride, size_t row_bytes, unsigned rows)
{
    if (!destination || !source) return 0;
    Ps4KitPlaneRows src_span, dst_span;
    if (!ps4_kit_plane_row_span(source_bytes, source_first, source_stride, row_bytes, rows, &src_span) ||
        !ps4_kit_plane_row_span(destination_bytes, destination_first, destination_stride, row_bytes, rows, &dst_span))
        return 0;
    const uintptr_t src = (uintptr_t)source, dst = (uintptr_t)destination;
    if (src_span.end - 1 > UINTPTR_MAX - src || dst_span.end - 1 > UINTPTR_MAX - dst)
        return 0;
    const uintptr_t a = src + src_span.low, b = dst + dst_span.low;
    const size_t n = src_span.end - src_span.low, m = dst_span.end - dst_span.low;
    if (a <= b ? b - a < n : a - b < m) return 0;

    const uint8_t *input = (const uint8_t *)source;
    uint8_t *output = (uint8_t *)destination;
    for (unsigned row = 0; row < rows; ++row) {
        const size_t in_delta = (size_t)row * src_span.pitch;
        const size_t out_delta = (size_t)row * dst_span.pitch;
        const size_t in_offset = source_stride < 0 ? source_first - in_delta : source_first + in_delta;
        const size_t out_offset = destination_stride < 0 ? destination_first - out_delta : destination_first + out_delta;
        memcpy(output + out_offset, input + in_offset, row_bytes);
    }
    return 1;
}

// Existing compact-destination contract (same validation and no writes on
// failure). Keep the original argument types and behavior for consumers.
static inline int ps4_kit_plane_copy_rows(void *destination, size_t destination_bytes,
                                         const void *source, size_t source_bytes,
                                         size_t first_row, int stride,
                                         size_t row_bytes, unsigned rows)
{
    if (row_bytes > (size_t)PTRDIFF_MAX) return 0;
    return ps4_kit_plane_copy_rows_strided(destination, destination_bytes, 0,
        (ptrdiff_t)row_bytes, source, source_bytes, first_row,
        (ptrdiff_t)stride, row_bytes, rows);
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
