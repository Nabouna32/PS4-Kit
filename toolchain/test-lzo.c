/* SPDX-License-Identifier: MIT */
#include <lzo/lzo1f.h>
#include <lzo/lzo1x.h>
#include <lzo/lzoutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*codec_fn)(const lzo_bytep, lzo_uint, lzo_bytep, lzo_uintp, lzo_voidp);
static int roundtrip(const char *name, codec_fn compress, codec_fn decompress, lzo_uint work_size)
{
    lzo_byte input[2048], packed[2048 + 2048 / 16 + 64 + 3], restored[2048];
    const unsigned char motif[] = "PS4 Kit - données synthétiques LZO";
    for (size_t i = 0; i < sizeof(input); ++i) input[i] = motif[i % (sizeof(motif) - 1)];
    for (size_t i = 0; i < sizeof(input); i += 83) input[i] = (lzo_byte)(i & 255);
    lzo_uint packed_size = sizeof(packed), restored_size = sizeof(restored);
    void *work = malloc(work_size);
    if (!work) return 1;
    int rc = compress(input, sizeof(input), packed, &packed_size, work);
    free(work);
    if (rc != LZO_E_OK || packed_size >= sizeof(input)) return 2;
    rc = decompress(packed, packed_size, restored, &restored_size, NULL);
    if (rc != LZO_E_OK || restored_size != sizeof(input) || memcmp(input, restored, sizeof(input))) return 3;
    if (lzo_adler32(1, input, sizeof(input)) != lzo_adler32(1, restored, restored_size)) return 4;
    printf("%s : %lu -> %lu -> %lu octets\n", name, (unsigned long)sizeof(input), (unsigned long)packed_size, (unsigned long)restored_size);
    return 0;
}
int main(void)
{
    if (lzo_init() != LZO_E_OK || lzo_version() != LZO_VERSION || LZO_VERSION != 0x20a0u) return 1;
    if (roundtrip("LZO1X-1", lzo1x_1_compress, lzo1x_decompress_safe, LZO1X_1_MEM_COMPRESS)) return 2;
    if (roundtrip("LZO1X-999", lzo1x_999_compress, lzo1x_decompress_safe, LZO1X_999_MEM_COMPRESS)) return 3;
    if (roundtrip("LZO1F-1", lzo1f_1_compress, lzo1f_decompress_safe, LZO1F_MEM_COMPRESS)) return 4;
    return 0;
}
