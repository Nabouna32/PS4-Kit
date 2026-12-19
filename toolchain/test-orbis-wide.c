// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

size_t orbis_test_wcslen(const uint16_t *text);
uint16_t *orbis_test_wmemcpy(uint16_t *dst, const uint16_t *src, size_t count);
int orbis_test_wmemcmp(const uint16_t *left, const uint16_t *right, size_t count);

int main(void)
{
    const uint16_t text[] = {0x03a9, 0xd83d, 0xde42, 0};
    uint16_t dst[] = {0, 0, 0, 0xffff, 0xabcd};
    const uint16_t higher[] = {0x03a9, 0xd83e, 0xde42, 0};
    assert(orbis_test_wcslen(text) == 3);
    assert(orbis_test_wcslen(text + 3) == 0);
    assert(orbis_test_wmemcpy(dst, text, 4) == dst);
    assert(dst[4] == 0xabcd);
    assert(orbis_test_wmemcmp(dst, text, 4) == 0);
    assert(orbis_test_wmemcmp(text, higher, 4) < 0);
    assert(orbis_test_wmemcmp(higher, text, 4) > 0);
    assert(orbis_test_wmemcmp(text, higher, 1) == 0);
    return 0;
}
