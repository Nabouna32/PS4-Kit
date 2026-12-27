/* SPDX-License-Identifier: MIT */
#include <bzlib.h>
#include <stdio.h>
#include <string.h>

enum { DATA_SIZE = 32768, BUFFER_SIZE = 65536 };
static char input[DATA_SIZE], compressed[BUFFER_SIZE], decoded[DATA_SIZE + 1];

static int buffers(void)
{
    unsigned n = sizeof(compressed), d = sizeof(decoded);
    if (BZ2_bzBuffToBuffCompress(compressed, &n, input, sizeof(input), 9, 0, 30) != BZ_OK ||
        BZ2_bzBuffToBuffDecompress(decoded, &d, compressed, n, 0, 0) != BZ_OK ||
        d != sizeof(input) || memcmp(input, decoded, d) != 0)
        return 0;
    d = sizeof(input) - 1;
    if (BZ2_bzBuffToBuffDecompress(decoded, &d, compressed, n, 0, 0) != BZ_OUTBUFF_FULL)
        return 0;
    d = sizeof(decoded);
    if (BZ2_bzBuffToBuffDecompress(decoded, &d, compressed, n - 1, 0, 0) != BZ_UNEXPECTED_EOF)
        return 0;
    /* Block CRC follows the four-byte stream header and six-byte block magic. */
    compressed[10] ^= 1;
    d = sizeof(decoded);
    int rc = BZ2_bzBuffToBuffDecompress(decoded, &d, compressed, n, 0, 0);
    compressed[10] ^= 1;
    return rc == BZ_DATA_ERROR;
}

static int streaming(void)
{
    bz_stream c, d;
    memset(&c, 0, sizeof(c)); memset(&d, 0, sizeof(d));
    if (BZ2_bzCompressInit(&c, 9, 0, 30) != BZ_OK) return 0;
    c.next_in = input; c.avail_in = sizeof(input)/2;
    c.next_out = compressed; c.avail_out = sizeof(compressed);
    int rc = BZ_RUN_OK;
    for (unsigned i = 0; i < 128 && c.avail_in; ++i) {
        rc = BZ2_bzCompress(&c, BZ_RUN);
        if (rc != BZ_RUN_OK || !c.avail_out) break;
    }
    if (rc != BZ_RUN_OK || c.avail_in) { BZ2_bzCompressEnd(&c); return 0; }
    c.next_in = input + sizeof(input)/2; c.avail_in = sizeof(input)/2;
    for (unsigned i = 0; i < 128; ++i) {
        rc = BZ2_bzCompress(&c, BZ_FINISH);
        if (rc != BZ_FINISH_OK || !c.avail_out) break;
    }
    unsigned n = sizeof(compressed) - c.avail_out;
    int ok = rc == BZ_STREAM_END && c.avail_in == 0;
    BZ2_bzCompressEnd(&c);
    if (!ok || BZ2_bzDecompressInit(&d, 0, 0) != BZ_OK) return 0;
    d.next_in = compressed; d.avail_in = n;
    d.next_out = decoded; d.avail_out = sizeof(decoded);
    for (unsigned i = 0; i < 128; ++i) {
        rc = BZ2_bzDecompress(&d);
        if (rc != BZ_OK || !d.avail_out) break;
    }
    ok = rc == BZ_STREAM_END && !d.avail_in &&
         d.avail_out == 1 && memcmp(input, decoded, sizeof(input)) == 0;
    BZ2_bzDecompressEnd(&d);
    return ok;
}

static int concatenate(void)
{
    unsigned n1 = sizeof(compressed), n2, first = sizeof(input)/2;
    if (BZ2_bzBuffToBuffCompress(compressed, &n1, input, first, 9, 0, 30) != BZ_OK)
        return 0;
    n2 = sizeof(compressed) - n1;
    if (BZ2_bzBuffToBuffCompress(compressed + n1, &n2, input + first, first, 9, 0, 30) != BZ_OK)
        return 0;
    bz_stream d;
    memset(&d, 0, sizeof(d));
    if (BZ2_bzDecompressInit(&d, 0, 0) != BZ_OK) return 0;
    d.next_in = compressed; d.avail_in = n1 + n2;
    d.next_out = decoded; d.avail_out = sizeof(decoded);
    int rc = BZ_OK;
    for (unsigned i = 0; i < 128 && rc == BZ_OK; ++i) rc = BZ2_bzDecompress(&d);
    int ok = rc == BZ_STREAM_END && d.avail_in == n2 &&
             d.next_in == compressed + n1 && d.next_out == decoded + first;
    BZ2_bzDecompressEnd(&d);
    if (!ok) return 0;
    memset(&d, 0, sizeof(d));
    if (BZ2_bzDecompressInit(&d, 0, 0) != BZ_OK) return 0;
    d.next_in = compressed + n1; d.avail_in = n2;
    d.next_out = decoded + first; d.avail_out = sizeof(decoded) - first;
    rc = BZ_OK;
    for (unsigned i = 0; i < 128 && rc == BZ_OK; ++i) rc = BZ2_bzDecompress(&d);
    ok = rc == BZ_STREAM_END && d.avail_in == 0 && d.avail_out == 1 &&
         memcmp(input, decoded, sizeof(input)) == 0;
    BZ2_bzDecompressEnd(&d);
    return ok;
}

static int files(void)
{
    FILE *f = tmpfile();
    if (!f) return 0;
    int error = BZ_OK, ok = 0;
    BZFILE *w = BZ2_bzWriteOpen(&error, f, 9, 0, 30);
    if (w && error == BZ_OK) {
        BZ2_bzWrite(&error, w, input, sizeof(input));
        if (error == BZ_OK) {
            unsigned in = 0, out = 0;
            BZ2_bzWriteClose(&error, w, 0, &in, &out);
            if (error == BZ_OK && in == sizeof(input) && out && fflush(f) == 0) {
                rewind(f);
                BZFILE *r = BZ2_bzReadOpen(&error, f, 0, 0, NULL, 0);
                if (r && error == BZ_OK) {
                    unsigned pos = 0;
                    while (error == BZ_OK && pos < sizeof(decoded)) {
                        int n = BZ2_bzRead(&error, r, decoded + pos, sizeof(decoded) - pos);
                        if (n <= 0) break;
                        pos += (unsigned)n;
                    }
                    ok = error == BZ_STREAM_END && pos == sizeof(input) &&
                         memcmp(input, decoded, pos) == 0;
                    BZ2_bzReadClose(&error, r);
                }
            }
        } else BZ2_bzWriteClose(&error, w, 1, NULL, NULL);
    }
    fclose(f);
    return ok;
}

static void *reject_alloc(void *opaque, int count, int size)
{
    (void)opaque; (void)count; (void)size;
    return NULL;
}
static void reject_free(void *opaque, void *ptr) { (void)opaque; (void)ptr; }

int main(void)
{
    if (strncmp(BZ2_bzlibVersion(), "1.0.8,", 6) != 0) return 1;
    for (unsigned i = 0; i < sizeof(input); ++i) input[i] = (char)((i*13+i/11)%251);
    if (!buffers()) return 2;
    if (!streaming()) return 3;
    if (!concatenate()) return 4;
    if (!files()) return 5;
    bz_stream s;
    memset(&s, 0, sizeof(s)); s.bzalloc = reject_alloc; s.bzfree = reject_free;
    if (BZ2_bzCompressInit(&s, 9, 0, 30) != BZ_MEM_ERROR) return 6;
    puts("PASS bzip2 1.0.8 : buffer, streaming concaténé, stdio, CRC/troncature/limites");
    return 0;
}
