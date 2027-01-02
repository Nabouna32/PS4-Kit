// SPDX-License-Identifier: MIT
#define _XOPEN_SOURCE 700
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uchar.h>
#include <wchar.h>

#ifdef __ORBIS__
#include <orbis/libkernel.h>
#ifndef BUILD_ID
#error BUILD_ID required
#endif
#else
#define BUILD_ID "host"
#endif

static void report(const char *fmt, ...)
{
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(line)) return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stdout);
#endif
}

static bool check_bmp(const char *bytes, size_t count, wchar_t expected)
{
    mbstate_t decode = {0}, encode = {0};
    wchar_t result = 0;
    char roundtrip[MB_LEN_MAX] = {0};
    const size_t read = mbrtowc(&result, bytes, count, &decode);
    const size_t written = wcrtomb(roundtrip, expected, &encode);
    const bool valid = read == count && result == expected && mbsinit(&decode) &&
        written == count && memcmp(roundtrip, bytes, count) == 0 && mbsinit(&encode);
    report("LOCALE BMP code=%04x read=%zu written=%zu valid=%d\n",
           (unsigned)expected, read, written, valid);
    return valid;
}

static bool check_restart(void)
{
    const char first[] = "\xc3", second[] = "\xa9", invalid[] = "\xff";
    mbstate_t state = {0};
    wchar_t result = 0;
    size_t read = mbrtowc(&result, first, 1, &state);
    bool partial = read == (size_t)-2 && !mbsinit(&state);
    size_t next = 0;
    bool complete = false;
    if (partial) {
        next = mbrtowc(&result, second, 1, &state);
        complete = next == 1 && result == (wchar_t)0xe9 && mbsinit(&state);
    }
    mbstate_t bad = {0}; // Error leaves conversion state unspecified.
    errno = 0;
    size_t rejected = mbrtowc(&result, invalid, 1, &bad);
    int error = errno;
    mbstate_t fresh = {0};
    bool recovery = mbrtowc(&result, "A", 1, &fresh) == 1 &&
        result == (wchar_t)'A' && mbsinit(&fresh);
    bool valid = partial && complete && rejected == (size_t)-1 &&
        error == EILSEQ && recovery;
    report("LOCALE restart partial=%d complete=%d eilseq=%d fresh=%d valid=%d\n",
           partial, complete, rejected == (size_t)-1 && error == EILSEQ, recovery, valid);
    return valid;
}

static bool check_unicode(void)
{
    const char emoji[] = "\xf0\x9f\x98\x80";
    mbstate_t d32 = {0}, e32 = {0}, d16 = {0}, e16 = {0};
    char32_t cp = 0;
    char16_t high = 0, low = 0;
    char b32[MB_LEN_MAX] = {0}, b16[MB_LEN_MAX] = {0};
    size_t read32 = mbrtoc32(&cp, emoji, 4, &d32);
    size_t write32 = c32rtomb(b32, (char32_t)0x1f600, &e32);
    bool valid32 = read32 == 4 && cp == (char32_t)0x1f600 && mbsinit(&d32) &&
        write32 == 4 && memcmp(b32, emoji, 4) == 0 && mbsinit(&e32);
    size_t read16 = mbrtoc16(&high, emoji, 4, &d16);
    size_t read_low = (size_t)-1;
    if (read16 == 4 && high == (char16_t)0xd83d)
        read_low = mbrtoc16(&low, "", 1, &d16);
    size_t write_high = c16rtomb(b16, (char16_t)0xd83d, &e16);
    size_t write_low = (size_t)-1;
    if (write_high == 0)
        write_low = c16rtomb(b16, (char16_t)0xde00, &e16);
    bool valid16 = read16 == 4 && high == (char16_t)0xd83d &&
        read_low == (size_t)-3 && low == (char16_t)0xde00 && mbsinit(&d16) &&
        write_high == 0 && write_low == 4 && memcmp(b16, emoji, 4) == 0 && mbsinit(&e16);
    report("LOCALE C32 cp=%x read=%zu written=%zu valid=%d\n",
           (unsigned)cp, read32, write32, valid32);
    report("LOCALE C16 high=%x low=%x deferred=%d encode=%d valid=%d\n",
           (unsigned)high, (unsigned)low, read_low == (size_t)-3,
           write_high == 0 && write_low == 4, valid16);
    return valid32 && valid16;
}

int main(void)
{
    report("LOCALE BEGIN build=%s wchar_bits=%zu char16_bits=%zu char32_bits=%zu\n",
           BUILD_ID, sizeof(wchar_t)*CHAR_BIT, sizeof(char16_t)*CHAR_BIT, sizeof(char32_t)*CHAR_BIT);
    locale_t initial = uselocale((locale_t)0);
    if (!initial) {
        report("LOCALE current errno=%d\nLOCALE END valid=0\n", errno);
        return 1;
    }
    locale_t c = newlocale(LC_CTYPE_MASK, "C", (locale_t)0);
    if (!c) {
        report("LOCALE C missing errno=%d\nLOCALE END valid=0\n", errno);
        return 1;
    }
    locale_t before = uselocale(c);
    if (!before) {
        const int error = errno;
        freelocale(c);
        report("LOCALE C activation errno=%d\nLOCALE END valid=0\n", error);
        return 1;
    }
    bool valid = before == initial && MB_CUR_MAX == 1;
    const bool ascii = MB_CUR_MAX == 1 && check_bmp("A", 1, (wchar_t)0x41);
    valid = ascii && valid;
    const char *names[] = {"C.UTF-8", "C.utf8", "en_US.UTF-8"};
    locale_t utf = (locale_t)0;
    const char *selected = NULL;
    for (size_t i = 0; i < sizeof(names)/sizeof(names[0]); ++i) {
        errno = 0;
        utf = newlocale(LC_CTYPE_MASK, names[i], (locale_t)0);
        const int error = errno;
        report("LOCALE try=%s available=%d errno=%d\n", names[i], utf != (locale_t)0, utf ? 0 : error);
        if (utf) { selected = names[i]; break; }
    }
    bool utf_active = false;
    if (utf) {
        locale_t prior_utf = uselocale(utf);
        utf_active = prior_utf != (locale_t)0;
        if (!utf_active) report("LOCALE UTF activation errno=%d\n", errno);
        if (utf_active) {
            const size_t max = MB_CUR_MAX;
            report("LOCALE selected=%s mb_cur_max=%zu\n", selected, max);
            // Do not call conversion routines with an inconsistent bound.
            if (max < 4 || max > MB_LEN_MAX) valid = false;
            else {
                const bool bmp_a = check_bmp("A", 1, (wchar_t)0x41);
                const bool bmp_e = check_bmp("\xc3\xa9", 2, (wchar_t)0xe9);
                const bool bmp_om = check_bmp("\xe0\xa5\x90", 3, (wchar_t)0x950);
                const bool restart = check_restart();
                const bool unicode = check_unicode();
                valid = valid && prior_utf == c && bmp_a && bmp_e && bmp_om && restart && unicode;
            }
        }
        else valid = false;
    } else {
        report("LOCALE UTF unavailable; no UTF result claimed\n");
        valid = false;
    }
    locale_t previous = uselocale(initial);
    const bool active_is_initial = previous != (locale_t)0 &&
        uselocale((locale_t)0) == initial;
    const bool restored = active_is_initial && previous == (utf_active ? utf : c);
    // Never free a currently active locale after a failed restoration,
    // and don't release the initial locale or the same object twice.
    if (active_is_initial) {
        if (utf && utf != c && utf != initial) freelocale(utf);
        if (c != initial) freelocale(c);
    }
    report("LOCALE restore=%d valid=%d\n", restored, restored && valid);
    report("LOCALE END valid=%d\n", restored && valid);
    return restored && valid ? 0 : 1;
}
