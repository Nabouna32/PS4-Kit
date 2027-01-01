// SPDX-License-Identifier: MIT
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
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


static void stridedCopyTests(void)
{
    unsigned tested=0;
    uint8_t input[96], output[96], expected[96], original[96];
    for(size_t i=0;i<sizeof(input);++i) input[i]=(uint8_t)(i*17u+11u);
    memcpy(original,input,sizeof(input));
    // Both signs and independent nonzero origins/row padding, using an
    // independent small reference loop and comparing the whole allocation.
    for(unsigned rows=1;rows<=4;++rows)
    for(size_t width=1;width<=7;++width)
    for(size_t ip=width;ip<width+4;++ip)
    for(size_t op=width;op<width+4;++op)
    for(int reverse_in=0;reverse_in<2;++reverse_in)
    for(int reverse_out=0;reverse_out<2;++reverse_out)
    for(size_t base=1;base<=3;++base) {
        const size_t first_in=base+(reverse_in?(rows-1)*ip:0);
        const size_t first_out=base+2+(reverse_out?(rows-1)*op:0);
        const ptrdiff_t si=reverse_in?-(ptrdiff_t)ip:(ptrdiff_t)ip;
        const ptrdiff_t so=reverse_out?-(ptrdiff_t)op:(ptrdiff_t)op;
        const size_t in_size=base+(rows-1)*ip+width;
        const size_t out_size=base+2+(rows-1)*op+width;
        memset(output,0xa5,sizeof(output));
        memset(expected,0xa5,sizeof(expected));
        for(unsigned r=0;r<rows;++r) for(size_t x=0;x<width;++x)
            expected[(ptrdiff_t)first_out+(ptrdiff_t)r*so+x]=input[(ptrdiff_t)first_in+(ptrdiff_t)r*si+x];
        assert(ps4_kit_plane_copy_rows_strided(output,out_size,first_out,so,
                   input,in_size,first_in,si,width,rows));
        assert(!memcmp(expected,output,sizeof(output)) && !memcmp(original,input,sizeof(input)));
        // A one-byte-short allocation on either side must not alter output.
        assert(!ps4_kit_plane_copy_rows_strided(output,out_size-1,first_out,so,
                   input,in_size,first_in,si,width,rows));
        assert(!ps4_kit_plane_copy_rows_strided(output,out_size,first_out,so,
                   input,in_size-1,first_in,si,width,rows));
        assert(!memcmp(expected,output,sizeof(output)));
        ++tested;
    }
    // Compact API delegates without changing its original row order,
    // boundaries or refusal behavior.
    unsigned compact_tested=0;
    for(unsigned rows=1;rows<=4;++rows)
    for(size_t width=1;width<=7;++width)
    for(size_t pitch=width;pitch<width+4;++pitch)
    for(int reverse=0;reverse<2;++reverse)
    for(size_t base=1;base<=3;++base) {
        const size_t first=base+(reverse?(rows-1)*pitch:0);
        const int stride=reverse?-(int)pitch:(int)pitch;
        const size_t in_size=base+(rows-1)*pitch+width;
        const size_t out_size=rows*width;
        memset(output,0xa5,sizeof(output));
        memset(expected,0xa5,sizeof(expected));
        for(unsigned r=0;r<rows;++r) for(size_t x=0;x<width;++x)
            expected[(size_t)r*width+x]=input[(ptrdiff_t)first+(ptrdiff_t)r*stride+x];
        assert(ps4_kit_plane_copy_rows(output,out_size,input,in_size,first,stride,width,rows));
        assert(!memcmp(expected,output,sizeof(output)));
        assert(!ps4_kit_plane_copy_rows(output,out_size-1,input,in_size,first,stride,width,rows));
        assert(!ps4_kit_plane_copy_rows(output,out_size,input,in_size-1,first,stride,width,rows));
        assert(!memcmp(expected,output,sizeof(output)));
        ++compact_tested;
    }
    // Same allocation with independently disjoint visible spans is safe.
    memset(output,0xa5,sizeof(output));
    memcpy(output,input,16);
    assert(ps4_kit_plane_copy_rows_strided(output,96,24,7,output,96,0,8,2,2));
    assert(!memcmp(output+24,input,2) && !memcmp(output+31,input+8,2));
    memcpy(expected,output,sizeof(output));
    // Only the padding of the source would be written, but the span
    // overlaps; conservatively refuse as with the old compact API.
    assert(!ps4_kit_plane_copy_rows_strided(output,96,3,2,output,96,0,8,2,2));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,3,input,96,0,3,4,2));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,1,-6,input,96,0,6,4,2));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,6,input,96,1,-6,4,2));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,0,input,96,0,4,4,1));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,4,input,96,0,4,0,1));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,4,input,96,0,4,4,0));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,SIZE_MAX,4,input,96,0,4,4,1));
    assert(!ps4_kit_plane_copy_rows_strided(output,SIZE_MAX,0,4,input,96,0,4,4,1));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,4,input,SIZE_MAX,0,4,4,1));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,PTRDIFF_MIN,input,96,0,4,4,2));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,4,input,96,0,PTRDIFF_MIN,4,2));
    assert(!ps4_kit_plane_copy_rows_strided(output,96,0,4,(const void *)(UINTPTR_MAX-2),4,0,4,4,1));
    assert(!ps4_kit_plane_copy_rows_strided((void *)(UINTPTR_MAX-2),4,0,4,input,96,0,4,4,1));
    assert(!memcmp(expected,output,sizeof(output)));
    // A one-row surface may have an otherwise unused extreme signed stride.
    assert(ps4_kit_plane_copy_rows_strided(output,96,1,PTRDIFF_MIN,input,96,3,PTRDIFF_MIN,4,1));
    assert(!memcmp(output+1,input+3,4));
    assert(ps4_kit_plane_copy_rows(output,96,input,96,3,INT_MIN,4,1));
    assert(!memcmp(output,input+3,4));
    printf("Plane strided copy: %u layouts and %u compact layouts + truncation/overlap/limits PASS\n",tested,compact_tested);
}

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
    stridedCopyTests();
    return 0;
}
