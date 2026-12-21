// SPDX-License-Identifier: MIT
#include <ps4-kit/videodec2.h>
#include <assert.h>

#ifdef __ORBIS__
// Forcer la résolution des neuf imports sans exécuter d’appel sur cible.
#define IMPORT(name) __typeof__(&sceVideodec2##name) volatile ref_##name = &sceVideodec2##name
IMPORT(QueryComputeMemoryInfo);
IMPORT(AllocateComputeQueue);
IMPORT(ReleaseComputeQueue);
IMPORT(QueryDecoderMemoryInfo);
IMPORT(CreateDecoder);
IMPORT(DeleteDecoder);
IMPORT(Decode);
IMPORT(Flush);
IMPORT(GetPictureInfo);
int main(void) { return ref_Decode == 0; }
#else
enum { WIDTH = 1920, HEIGHT = 1080, CODED = 1088, STRIDE = 2048 };
static uint8_t src[STRIDE * CODED * 3 / 2], dst[WIDTH * HEIGHT * 3 / 2];
int main(void)
{
    Ps4KitVd2Picture p = {.size = sizeof(p), .valid = 1, .count = 1,
        .codec = PS4_KIT_VD2_AVC, .width = WIDTH, .pitch = WIDTH, .height = CODED,
        .base = src, .bytes = sizeof(src), .format = PS4_KIT_VD2_NV12, .stride = STRIDE};
    memset(src, 0xee, sizeof(src));
    for (size_t y = 0; y < CODED * 3 / 2; ++y)
        memset(src + y * STRIDE, y % 223, WIDTH);
#define COPY(n) ps4_kit_vd2_copy_nv12(&p, sizeof(src), WIDTH, HEIGHT, CODED, dst, (n))
    assert(!COPY(sizeof(dst) - 1));
    assert(COPY(sizeof(dst)));
    for (size_t i = 0; i < sizeof(dst); ++i) {
        size_t y = i / WIDTH;
        assert(dst[i] == (y < HEIGHT ? y : y + 8) % 223);
    }
    p.height = HEIGHT;
    assert(COPY(sizeof(dst)));
    p.bytes--;
    assert(!COPY(sizeof(dst)));
    p.bytes += 2;
    assert(!COPY(sizeof(dst)));
    p.bytes = sizeof(src);
    p.stride = WIDTH - 1;
    assert(!COPY(sizeof(dst)));
    p.stride = STRIDE;
    p.format = 99;
    assert(!COPY(sizeof(dst)));
    p.format = 0;
    p.base = NULL;
    assert(!COPY(sizeof(dst)));
    return 0;
}
#endif
