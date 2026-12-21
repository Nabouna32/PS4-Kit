// SPDX-License-Identifier: MIT
// BLAKE2s-256 sans clé (RFC 7693), uniquement pour des images NV12 complètes
// composées de blocs de 64 octets sur les cibles little-endian du laboratoire.
static uint32_t rotate_right(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32 - n));
}

static inline void mix(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d,
                       uint32_t x, uint32_t y)
{
    *a += *b + x;
    *d = rotate_right(*d ^ *a, 16);
    *c += *d;
    *b = rotate_right(*b ^ *c, 12);
    *a += *b + y;
    *d = rotate_right(*d ^ *a, 8);
    *c += *d;
    *b = rotate_right(*b ^ *c, 7);
}

static void hash_pixels(const uint8_t *pixels, uint32_t h[8])
{
    _Static_assert(FRAME_BYTES % 64 == 0 && FRAME_BYTES < UINT32_MAX, "BLAKE2s blocks");
    _Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "BLAKE2s byte order");
    static const uint32_t iv[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };
    static const uint8_t sigma[10][16] = {
        {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15},
        {14,10,4,8,9,15,13,6,1,12,0,2,11,7,5,3},
        {11,8,12,0,5,2,15,13,10,14,3,6,7,1,9,4},
        {7,9,3,1,13,12,11,14,2,6,5,10,4,0,15,8},
        {9,0,5,7,2,4,10,15,14,1,11,12,6,8,3,13},
        {2,12,6,10,0,11,8,3,4,13,7,5,15,14,1,9},
        {12,5,1,15,14,13,4,10,0,7,6,3,9,2,8,11},
        {13,11,7,14,12,1,3,9,5,0,15,4,8,6,2,10},
        {6,15,14,9,11,3,0,8,12,2,13,7,1,4,10,5},
        {10,2,8,4,7,6,1,5,15,11,9,14,3,12,13,0}
    };
    memcpy(h, iv, sizeof iv);
    h[0] ^= 0x01010020;
    for (uint32_t end = 64; end <= FRAME_BYTES; end += 64) {
        uint32_t v[16], m[16];
        memcpy(m, pixels + end - 64, sizeof m);
        memcpy(v, h, sizeof iv);
        memcpy(v + 8, iv, sizeof iv);
        v[12] ^= end;
        if (end == FRAME_BYTES) v[14] = ~v[14];
        for (unsigned r = 0; r < 10; ++r) {
            const uint8_t *s = sigma[r];
#define G(a,b,c,d,i) mix(&v[a], &v[b], &v[c], &v[d], m[s[i]], m[s[(i)+1]])
            G(0,4,8,12,0);
            G(1,5,9,13,2);
            G(2,6,10,14,4);
            G(3,7,11,15,6);
            G(0,5,10,15,8);
            G(1,6,11,12,10);
            G(2,7,8,13,12);
            G(3,4,9,14,14);
#undef G
        }
        for (unsigned i = 0; i < 8; ++i) h[i] ^= v[i] ^ v[i+8];
    }
}
