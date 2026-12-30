// SPDX-License-Identifier: MIT
#include <utf8proc.h>
#include <assert.h>
#include <string.h>

#ifndef UTF8PROC_STATIC
#error Static consumer must not inherit UTF8PROC_EXPORTS instead of UTF8PROC_STATIC.
#endif
#ifdef UTF8PROC_EXPORTS
#error Consumer must not export library definitions.
#endif

static void map_exact(const utf8proc_uint8_t *input, utf8proc_ssize_t length,
                      unsigned int options, const utf8proc_uint8_t *expected,
                      utf8proc_ssize_t size)
{
    utf8proc_uint8_t *output = NULL;
    assert(utf8proc_map(input, length, &output, options) == size);
    assert(output != NULL);
    assert(memcmp(output, expected, (size_t)size) == 0);
    assert(output[size] == 0);
    utf8proc_free(output);
}

int main(void)
{
    assert(strcmp(utf8proc_version(), "2.12.0") == 0);
    assert(strcmp(utf8proc_unicode_version(), "18.0.0") == 0);
    const utf8proc_uint8_t decomposed[] = {'e', 0xcc, 0x81};
    const utf8proc_uint8_t composed[] = {0xc3, 0xa9};
    map_exact(decomposed, 3, UTF8PROC_COMPOSE | UTF8PROC_STABLE, composed, 2);
    map_exact(composed, 2, UTF8PROC_DECOMPOSE | UTF8PROC_STABLE, decomposed, 3);

    const utf8proc_uint8_t strasse[] = {'S','t','r','a',0xc3,0x9f,'e'};
    const utf8proc_uint8_t folded[] = {'s','t','r','a','s','s','e'};
    map_exact(strasse, 7, UTF8PROC_CASEFOLD | UTF8PROC_COMPOSE, folded, 7);
    // Explicit-length data may contain NUL; it is not truncated.
    const utf8proc_uint8_t embedded[] = {'A',0,'B'};
    const utf8proc_uint8_t lowercase[] = {'a',0,'b'};
    map_exact(embedded, 3, UTF8PROC_CASEFOLD, lowercase, 3);

    // Regressions fixed upstream: CHARBOUND combined with normalization.
    const utf8proc_uint8_t input[] = {'e',0xcc,0x81,'x'};
    const utf8proc_uint8_t c_bound[] = {0xff,0xc3,0xa9,0xff,'x'};
    const utf8proc_uint8_t d_bound[] = {0xff,'e',0xcc,0x81,0xff,'x'};
    map_exact(input, 4, UTF8PROC_COMPOSE | UTF8PROC_CHARBOUND, c_bound, 5);
    map_exact(input, 4, UTF8PROC_DECOMPOSE | UTF8PROC_CHARBOUND, d_bound, 6);

    const utf8proc_uint8_t invalid[][4] = {
        {0xc0,0x80,0,0}, {0xed,0xa0,0x80,0}, {0xf4,0x90,0x80,0x80}, {0xe2,0x82,0,0}
    };
    const utf8proc_ssize_t lengths[] = {2,3,4,2};
    for (size_t i=0; i<sizeof(lengths)/sizeof(lengths[0]); ++i) {
        utf8proc_int32_t point = 0;
        utf8proc_uint8_t *output = NULL;
        assert(utf8proc_iterate(invalid[i], lengths[i], &point) == UTF8PROC_ERROR_INVALIDUTF8);
        assert(utf8proc_map(invalid[i], lengths[i], &output, UTF8PROC_COMPOSE) ==
               UTF8PROC_ERROR_INVALIDUTF8);
        assert(output == NULL);
    }
    assert(!utf8proc_codepoint_valid(0xd800));
    assert(!utf8proc_codepoint_valid(0x110000));
    assert(utf8proc_codepoint_valid(0x1f642));
    utf8proc_int32_t state = 0;
    assert(!utf8proc_grapheme_break_stateful('e', 0x301, &state));
    assert(utf8proc_grapheme_break_stateful(0x301, 'x', &state));
    state = 0;
    // Regional indicators pair, then break before the third.
    assert(!utf8proc_grapheme_break_stateful(0x1f1eb, 0x1f1f7, &state));
    assert(utf8proc_grapheme_break_stateful(0x1f1f7, 0x1f1e9, &state));
    return 0;
}
