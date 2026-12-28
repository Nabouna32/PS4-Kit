/* SPDX-License-Identifier: MIT */
#include <fstrcmp.h>
#include <locale.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "fstrcmp ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
static int comparisons(void)
{
    const unsigned char same_a[] = {1,0,2,3}, same_b[] = {1,0,2,3};
    const unsigned char other[] = {1,0,9,3};
    CHECK(fstrcmp("kit", "kit") == 1.0);
    CHECK(fstrcmpi("kit", "kit") == FSTRCMPI_IDENTICAL);
    CHECK(fstrcmp("abc", "axc") > 0.66 && fstrcmp("abc", "axc") < 0.67);
    CHECK(fstrcmpi("abc", "axc") == 6667);
    CHECK(fstrcmp("", "") == 1.0 && fstrcmpi("", "") == FSTRCMPI_IDENTICAL);
    CHECK(fstrcmp("a", "") == 0.0 && fstrcmpi("", "a") == 0);
    CHECK(fmemcmp(NULL, 0, NULL, 0) == 1.0 && fmemcmpi(NULL, 0, NULL, 0) == FSTRCMPI_IDENTICAL);
    CHECK(fmemcmp(same_a, sizeof(same_a), same_b, sizeof(same_b)) == 1.0);
    CHECK(fmemcmpi(same_a, sizeof(same_a), other, sizeof(other)) == 7500);
    CHECK(fstrcasecmp("Kit", "kIT") == 1.0 && fstrcasecmpi("Kit", "kIT") == FSTRCMPI_IDENTICAL);
    CHECK(fwcscmp(L"é", L"é") == 1.0 && fwcscmpi(L"é", L"é") == FSTRCMPI_IDENTICAL);
    CHECK(fwcscmp(L"", L"") == 1.0 && fwcscmpi(L"", L"") == FSTRCMPI_IDENTICAL);
    CHECK(fwcscmpi(L"abc", L"axc") == 6667);
    CHECK(fwcscmpi(L"𐐀", L"𐐀") == FSTRCMPI_IDENTICAL);
    CHECK(fstrcoll("abc", "axc") > 0.66 && fstrcolli("abc", "axc") == 6667);
    CHECK(fstrcolli("", "") == FSTRCMPI_IDENTICAL);
    return 0;
}
static void *worker(void *unused)
{
    (void)unused;
    for (unsigned i = 0; i < 200; ++i)
        if (comparisons()) return (void *)(uintptr_t)1;
    return NULL;
}
int main(void)
{
    CHECK(setlocale(LC_CTYPE, "C") != NULL);
    CHECK(comparisons() == 0);
    /* Les threads utilisent une locale fixe et des chaînes ordinaires. */
    pthread_t workers[4];
    unsigned started = 0;
    for (; started < 4; ++started)
        if (pthread_create(&workers[started], NULL, worker, NULL)) break;
    int success = started == 4;
    for (unsigned i = 0; i < started; ++i) {
        void *result = NULL;
        if (pthread_join(workers[i], &result) || result) success = 0;
    }
    CHECK(success);
#if !defined(__ORBIS__)
    CHECK(setlocale(LC_CTYPE, "C.UTF-8") != NULL);
    CHECK(fstrcoll("été", "été") == 1.0 && fstrcolli("été", "été") == FSTRCMPI_IDENTICAL);
    CHECK(fstrcolli("é", "e") == 0);
#endif
    puts("fstrcmp : scores, octets NUL, wchar natif, locale explicite et quatre appels concurrents");
    return 0;
}
