/* SPDX-License-Identifier: MIT */
#include <linebreak.h>
#include <wordbreak.h>
#include <graphemebreak.h>
#include <stdio.h>
#include <string.h>

#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define REQUIRE(c) do { if (!(c)) { fprintf(stderr, "Échec ligne %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
    /* e + accent, espace, deux idéogrammes, espace, femme ZWJ ordinateur. */
    const utf32_t u32[] = {0x65,0x301,0x20,0x4e00,0x4e8c,0x20,0x1f469,0x200d,0x1f4bb};
    const utf16_t u16[] = {0x65,0x301,0x20,0x4e00,0x4e8c,0x20,0xd83d,0xdc69,0x200d,0xd83d,0xdcbb};
    const utf8_t u8[] = {0x65,0xcc,0x81,0x20,0xe4,0xb8,0x80,0xe4,0xba,0x8c,0x20,
                         0xf0,0x9f,0x91,0xa9,0xe2,0x80,0x8d,0xf0,0x9f,0x92,0xbb};
    const unsigned e8[] = {0,2,3,6,9,10,14,17,21};
    const unsigned e16[] = {0,1,2,3,4,5,7,8,10};
    char b8[COUNT(u8)], b16[COUNT(u16)], b32[COUNT(u32)], points[COUNT(u32)];
    REQUIRE(unibreak_version == 0x0800 && UNIBREAK_VERSION == 0x0800);
    init_linebreak(); init_wordbreak(); init_graphemebreak();
    set_linebreaks_utf8(u8,COUNT(u8),"en",b8);
    set_linebreaks_utf16(u16,COUNT(u16),"en",b16);
    set_linebreaks_utf32(u32,COUNT(u32),"en",b32);
    REQUIRE(b32[0]==LINEBREAK_NOBREAK && b32[2]==LINEBREAK_ALLOWBREAK &&
            b32[3]==LINEBREAK_ALLOWBREAK && b32[6]==LINEBREAK_NOBREAK);
    REQUIRE(set_linebreaks_utf8_per_code_point(u8,COUNT(u8),"en",points)==COUNT(u32));
    REQUIRE(!memcmp(points,b32,COUNT(u32)));
    REQUIRE(set_linebreaks_utf16_per_code_point(u16,COUNT(u16),"en",points)==COUNT(u32));
    REQUIRE(!memcmp(points,b32,COUNT(u32)));
    for (unsigned i=0;i<COUNT(u32);++i) {
        REQUIRE(b8[e8[i]]==b32[i] && b16[e16[i]]==b32[i]);
    }
    REQUIRE(b8[1]==LINEBREAK_INSIDEACHAR && b16[6]==LINEBREAK_INSIDEACHAR);
    set_wordbreaks_utf8(u8,COUNT(u8),"en",b8);
    set_wordbreaks_utf16(u16,COUNT(u16),"en",b16);
    set_wordbreaks_utf32(u32,COUNT(u32),"en",b32);
    REQUIRE(b32[0]==WORDBREAK_NOBREAK && b32[1]==WORDBREAK_BREAK &&
            b32[3]==WORDBREAK_BREAK);
    for (unsigned i=0;i<COUNT(u32);++i) {
        REQUIRE(b8[e8[i]]==b32[i] && b16[e16[i]]==b32[i]);
    }
    REQUIRE(b8[1]==WORDBREAK_INSIDEACHAR && b16[6]==WORDBREAK_INSIDEACHAR);
    set_graphemebreaks_utf8(u8,COUNT(u8),"en",b8);
    set_graphemebreaks_utf16(u16,COUNT(u16),"en",b16);
    set_graphemebreaks_utf32(u32,COUNT(u32),"en",b32);
    REQUIRE(b32[0]==GRAPHEMEBREAK_NOBREAK && b32[1]==GRAPHEMEBREAK_BREAK &&
            b32[6]==GRAPHEMEBREAK_NOBREAK && b32[7]==GRAPHEMEBREAK_NOBREAK &&
            b32[8]==GRAPHEMEBREAK_BREAK);
    for (unsigned i=0;i<COUNT(u32);++i) {
        REQUIRE(b8[e8[i]]==b32[i] && b16[e16[i]]==b32[i]);
    }
    REQUIRE(b8[1]==GRAPHEMEBREAK_INSIDEACHAR && b16[6]==GRAPHEMEBREAK_INSIDEACHAR);
    puts("PASS segmentation UTF8/16/32, CJK, accent, emoji ZWJ");
    return 0;
}
