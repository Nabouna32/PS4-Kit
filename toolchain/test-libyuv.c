// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "libyuv.h"

#ifdef __cplusplus
using namespace libyuv;
#endif

#define VERIFY(x) do { if (!(x)) { fprintf(stderr, "libyuv: ligne %d\n", __LINE__); return 1; } } while (0)
enum { W = 37, H = 9, CW = (W + 1) / 2, CH = (H + 1) / 2 };

static int convert(int flags, uint8_t* argb) {
    uint8_t y[W * H], u[CW * CH], v[CW * CH];
    uint8_t ny[W * H], uv[CW * CH * 2], ry[W * H], ru[CW * CH], rv[CW * CH];
    uint16_t p010_y[W * H], p010_uv[CW * CH * 2];
    VERIFY((MaskCpuFlags(flags) & kCpuInitialized) != 0);
    for (unsigned i = 0; i < sizeof(y); ++i) {
        y[i] = (uint8_t)(16 + (i * 13) % 220);
        p010_y[i] = (uint16_t)y[i] << 8;
    }
    for (unsigned i = 0; i < sizeof(u); ++i) {
        u[i] = (uint8_t)(16 + (i * 7) % 225);
        v[i] = (uint8_t)(240 - (i * 11) % 225);
        p010_uv[2 * i] = (uint16_t)u[i] << 8;
        p010_uv[2 * i + 1] = (uint16_t)v[i] << 8;
    }
    VERIFY(I420ToNV12(y, W, u, CW, v, CW, ny, W, uv, 2 * CW, W, H) == 0);
    VERIFY(memcmp(y, ny, sizeof(y)) == 0);
    for (unsigned i = 0; i < sizeof(u); ++i)
        VERIFY(uv[2 * i] == u[i] && uv[2 * i + 1] == v[i]);
    VERIFY(NV12ToI420(ny, W, uv, 2 * CW, ry, W, ru, CW, rv, CW, W, H) == 0);
    VERIFY(memcmp(ry, y, sizeof(y)) == 0 && memcmp(ru, u, sizeof(u)) == 0 && memcmp(rv, v, sizeof(v)) == 0);
    memset(ny, 0, sizeof(ny)); memset(uv, 0, sizeof(uv));
    VERIFY(P010ToNV12(p010_y, W, p010_uv, 2 * CW, ny, W, uv, 2 * CW, W, H) == 0);
    VERIFY(memcmp(y, ny, sizeof(y)) == 0);
    for (unsigned i = 0; i < sizeof(u); ++i)
        VERIFY(uv[2 * i] == u[i] && uv[2 * i + 1] == v[i]);
    VERIFY(NV12ToARGB(ny, W, uv, 2 * CW, argb, W * 4, W, H) == 0);
    for (unsigned i = 3; i < W * H * 4; i += 4) VERIFY(argb[i] == 255);
    memset(y, 73, sizeof(y)); memset(u, 128, sizeof(u)); memset(v, 128, sizeof(v));
    uint8_t sy[5 * 3], su[3 * 2], sv[3 * 2];
    VERIFY(I420Scale(y, W, u, CW, v, CW, W, H, sy, 5, su, 3, sv, 3, 5, 3, kFilterNone) == 0);
    for (unsigned i = 0; i < sizeof(sy); ++i) VERIFY(sy[i] == 73);
    for (unsigned i = 0; i < sizeof(su); ++i) VERIFY(su[i] == 128 && sv[i] == 128);
    // Le filtre box emploie une réciproque fixe entière : pour 37x9 -> 5x3,
    // les pixels constants 73 et 128 deviennent respectivement 72 et 127.
    // La borne d'un LSB est vérifiée indépendamment dans les deux voies.
    VERIFY(I420Scale(y, W, u, CW, v, CW, W, H, sy, 5, su, 3, sv, 3, 5, 3, kFilterBox) == 0);
    for (unsigned i = 0; i < sizeof(sy); ++i) VERIFY(sy[i] >= 72 && sy[i] <= 73);
    for (unsigned i = 0; i < sizeof(su); ++i)
        VERIFY(su[i] >= 127 && su[i] <= 128 && sv[i] >= 127 && sv[i] <= 128);
    uint8_t tiny_y[] = {1,2,3,4,5,6,7,8}, tiny_u[] = {10,11}, tiny_v[] = {20,21};
    uint8_t rot_y[8], rot_u[2], rot_v[2], expected[] = {5,1,6,2,7,3,8,4};
    VERIFY(I420Rotate(tiny_y, 4, tiny_u, 2, tiny_v, 2, rot_y, 2, rot_u, 1, rot_v, 1, 4, 2, kRotate90) == 0);
    VERIFY(memcmp(rot_y, expected, sizeof(expected)) == 0);
    VERIFY(memcmp(rot_u, tiny_u, 2) == 0 && memcmp(rot_v, tiny_v, 2) == 0);
    VERIFY(I420ToNV12(y, W, u, CW, v, CW, ny, W, uv, 2 * CW, 0, H) == -1);
    return 0;
}

int main(void) {
    uint8_t scalar[W * H * 4], jaguar[W * H * 4];
    int flags = kCpuInitialized | kCpuHasX86 | kCpuHasSSE2 | kCpuHasSSSE3 | kCpuHasSSE41 | kCpuHasSSE42;
    VERIFY(LIBYUV_VERSION == 2000);
    VERIFY(convert(kCpuInitialized, scalar) == 0);
    VERIFY(convert(flags, jaguar) == 0);
    for (unsigned i = 0; i < sizeof(scalar); ++i) {
        int diff = (int)scalar[i] - (int)jaguar[i];
        VERIFY(diff >= -1 && diff <= 1);
    }
    MaskCpuFlags(-1);
    puts("PASS libyuv : NV12/I420/P010, ARGB, échelle, rotation, erreur, scalaire/SSE");
    return 0;
}
