/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <xxhash.h>

int main(void)
{
    assert(XXH_versionNumber() == 804);
    /* Vecteurs connus indépendants du profil SIMD. */
    assert(XXH32("", 0, 0) == UINT32_C(0x02cc5d05));
    assert(XXH64("", 0, 0) == UINT64_C(0xef46db3751d8e999));
    assert(XXH3_64bits("", 0) == UINT64_C(0x2d06800538d394c2));
    assert(XXH32("abc", 3, 0) == UINT32_C(0x32d153ff));
    assert(XXH64("abc", 3, 0) == UINT64_C(0x44bc2cf5ad770999));

    unsigned char data[4099];
    for (size_t i = 0; i < sizeof(data); ++i)
        data[i] = (unsigned char)((i * 13 + 19) & 255);
    /* Entrée volontairement non alignée, longueurs non multiples d'un bloc. */
    const unsigned char *payload = data + 1;
    const size_t size = sizeof(data) - 1;
    const uint64_t seed = UINT64_C(0x123456789ab);
    XXH32_state_t *s32 = XXH32_createState();
    XXH64_state_t *s64 = XXH64_createState();
    XXH3_state_t *s3 = XXH3_createState();
    assert(s32 && s64 && s3);
    assert(XXH32_reset(s32, (XXH32_hash_t)seed) == XXH_OK);
    assert(XXH64_reset(s64, seed) == XXH_OK);
    assert(XXH3_128bits_reset_withSeed(s3, seed) == XXH_OK);
    for (size_t offset = 0; offset < size; )
    {
        const size_t length = size - offset < 53 ? size - offset : 53;
        assert(XXH32_update(s32, payload + offset, length) == XXH_OK);
        assert(XXH64_update(s64, payload + offset, length) == XXH_OK);
        assert(XXH3_128bits_update(s3, payload + offset, length) == XXH_OK);
        offset += length;
    }
    assert(XXH32_digest(s32) == XXH32(payload, size, (XXH32_hash_t)seed));
    assert(XXH64_digest(s64) == XXH64(payload, size, seed));
    XXH128_hash_t result = XXH3_128bits_digest(s3);
    assert(XXH128_isEqual(result, XXH3_128bits_withSeed(payload, size, seed)));
    XXH128_canonical_t canonical;
    XXH128_canonicalFromHash(&canonical, result);
    assert(XXH128_isEqual(result, XXH128_hashFromCanonical(&canonical)));
    assert(XXH3_64bits_reset(s3) == XXH_OK);
    assert(XXH3_64bits_update(s3, payload, size) == XXH_OK);
    assert(XXH3_64bits_digest(s3) == XXH3_64bits(payload, size));
    assert(XXH32_freeState(s32) == XXH_OK);
    assert(XXH64_freeState(s64) == XXH_OK);
    assert(XXH3_freeState(s3) == XXH_OK);
    return 0;
}
