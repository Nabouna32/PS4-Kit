// SPDX-License-Identifier: MIT
// Témoins synthétiques, matrices comparées à la référence Python du tag officiel.
#include <qrcodegen.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint8_t work[qrcodegen_BUFFER_LEN_MAX];
static uint8_t qr[qrcodegen_BUFFER_LEN_MAX];

static void check(int size, uint64_t expected)
{
    assert(qrcodegen_getSize(qr) == size);
    assert(!qrcodegen_getModule(qr, -1, 0));
    assert(!qrcodegen_getModule(qr, size, 0));
    assert(!qrcodegen_getModule(qr, 0, size));
    uint64_t hash = UINT64_C(14695981039346656037);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
            hash = (hash ^ (uint64_t)qrcodegen_getModule(qr, x, y)) * UINT64_C(1099511628211);
    assert(hash == expected);
}

int main(void)
{
    assert(qrcodegen_encodeText("PS4-KIT", work, qr, qrcodegen_Ecc_LOW,
                               1, 1, qrcodegen_Mask_0, false));
    check(21, UINT64_C(0xc90e8452f747081b));
    assert(qrcodegen_encodeText("https://example.invalid/ps4", work, qr, qrcodegen_Ecc_QUARTILE,
                               1, 40, qrcodegen_Mask_AUTO, false));
    check(29, UINT64_C(0x350f2e1bead11857));
    const uint8_t data[] = {0, 1, 2, 127, 128, 255};
    memcpy(work, data, sizeof(data));
    assert(qrcodegen_encodeBinary(work, sizeof(data), qr, qrcodegen_Ecc_HIGH,
                                  2, 2, qrcodegen_Mask_3, false));
    check(25, UINT64_C(0x1ab6b6950fe7c893));
    char numeric[501];
    for (size_t i = 0; i < sizeof(numeric) - 1; ++i)
        numeric[i] = "1234567890"[i % 10];
    numeric[500] = '\0';
    assert(qrcodegen_encodeText(numeric, work, qr, qrcodegen_Ecc_MEDIUM,
                               1, 40, qrcodegen_Mask_AUTO, false));
    check(57, UINT64_C(0x8902e0f00a80779f));
    for (size_t i = 0; i < 2953; ++i)
        work[i] = (uint8_t)i;
    assert(qrcodegen_encodeBinary(work, 2953, qr, qrcodegen_Ecc_LOW,
                                  40, 40, qrcodegen_Mask_0, false));
    check(177, UINT64_C(0x5751dec38ff33a59));
    memset(work, 0, 2954);
    assert(!qrcodegen_encodeBinary(work, 2954, qr, qrcodegen_Ecc_LOW,
                                   40, 40, qrcodegen_Mask_0, false));
    assert(!qrcodegen_encodeText(numeric, work, qr, qrcodegen_Ecc_HIGH,
                                1, 1, qrcodegen_Mask_AUTO, false));
    puts("PASS 5 matrices de référence, capacité binaire maximale, 2 refus");
    return 0;
}
