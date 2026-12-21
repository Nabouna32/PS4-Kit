// SPDX-License-Identifier: MIT
#include <ps4-kit/pixels.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

int main(void)
{
    const Ps4KitPixelFormat formats[] = {
        PS4_KIT_GRAY8, PS4_KIT_RGB8, PS4_KIT_RGBA8, PS4_KIT_BGRA8
    };
    const uint8_t samples[][4] = {{77}, {255,0,0}, {255,0,0,42}, {0,0,255,42}};
    uint8_t out[16];
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) {
            Ps4KitPixelLayout src = {1,1,4,4,formats[i]}, dst = {1,1,4,4,formats[j]};
            memset(out, 99, sizeof(out));
            CHECK(ps4_kit_pixels_blit(samples[i], src, out, dst) == PS4_KIT_PIXELS_OK);
            size_t bytes = ps4_kit_pixel_bytes(formats[j]);
            for (size_t k = 0; k < bytes; ++k) {
                unsigned expected = k == 3 && i < 2 ? 255 : i == 0 && k < 3 ? 77 : samples[j][k];
                CHECK(out[k] == expected);
            }
            CHECK(out[bytes] == 99);
        }
    }

    const uint8_t gray[] = {1,2,99,3,4};
    Ps4KitPixelLayout src = {2,2,3,5,PS4_KIT_GRAY8}, dst = {3,3,4,11,PS4_KIT_GRAY8};
    const uint8_t enlarged[] = {1,2,2,99,3,4,4,99,3,4,4,99};
    memset(out, 99, sizeof(out));
    CHECK(ps4_kit_pixels_blit(gray, src, out, dst) == PS4_KIT_PIXELS_OK);
    CHECK(!memcmp(out, enlarged, sizeof(enlarged)));
    CHECK(ps4_kit_pixels_blit(out, dst, out + 11, src) == PS4_KIT_PIXELS_OK);
    CHECK(!memcmp(out + 11, gray, sizeof(gray)));
    uint8_t before[16];
    memcpy(before, out, sizeof(out));
    CHECK(ps4_kit_pixels_blit(out, dst, out + 10, src) == PS4_KIT_PIXELS_OVERLAP);
    CHECK(ps4_kit_pixels_blit(out + 10, src, out, dst) == PS4_KIT_PIXELS_OVERLAP);
    CHECK(ps4_kit_pixels_blit(NULL, src, out, dst) == PS4_KIT_PIXELS_INVALID);
    dst.capacity--;
    CHECK(ps4_kit_pixels_blit(gray, src, out, dst) == PS4_KIT_PIXELS_RANGE);
    src.capacity--;
    CHECK(ps4_kit_pixels_blit(gray, src, out, src) == PS4_KIT_PIXELS_RANGE);
    src.stride = 1;
    CHECK(ps4_kit_pixels_blit(gray, src, out, src) == PS4_KIT_PIXELS_RANGE);
    src.stride = src.capacity = SIZE_MAX;
    CHECK(ps4_kit_pixels_blit(gray, src, out, src) == PS4_KIT_PIXELS_RANGE);
    src.width = 0;
    CHECK(ps4_kit_pixels_blit(gray, src, out, src) == PS4_KIT_PIXELS_INVALID);
    CHECK(!memcmp(before, out, sizeof(out)));
    return 0;
}
