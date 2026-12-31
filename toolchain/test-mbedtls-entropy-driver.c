// SPDX-License-Identifier: MIT
#include <psa/crypto_driver_random.h>
#include <psa/crypto.h>
#include <sys/random.h>
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>

int mbedtls_platform_get_entropy(psa_driver_get_entropy_flags_t flags, size_t *estimate,
                                 unsigned char *output, size_t size);
static ssize_t result;
static unsigned calls;
ssize_t getrandom(void *data, size_t size, unsigned int flags)
{
    ++calls;
    assert(flags == 0);
    if (result > 0) memset(data, 0x5a, (size_t)result < size ? (size_t)result : size);
    if (result < 0) errno = EIO;
    return result;
}
int main(void)
{
    unsigned char output[16];
    size_t bits = 1;
    assert(mbedtls_platform_get_entropy(0, NULL, output, sizeof output) == PSA_ERROR_INVALID_ARGUMENT);
    assert(mbedtls_platform_get_entropy(1, &bits, output, sizeof output) == PSA_ERROR_NOT_SUPPORTED && !bits && !calls);
    assert(mbedtls_platform_get_entropy(0, &bits, NULL, 1) == PSA_ERROR_INVALID_ARGUMENT && !bits);
    assert(mbedtls_platform_get_entropy(0, &bits, output, SIZE_MAX) == PSA_ERROR_INVALID_ARGUMENT && !bits);
    assert(mbedtls_platform_get_entropy(0, &bits, NULL, 0) == PSA_SUCCESS && !bits && !calls);
    result = sizeof output;
    assert(mbedtls_platform_get_entropy(0, &bits, output, sizeof output) == PSA_SUCCESS && bits == 128 && calls == 1);
    for (unsigned i = 0; i < sizeof output; ++i) assert(output[i] == 0x5a);
    const ssize_t bad[] = {-1, 0, 7, 17};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        memset(output, 0xff, sizeof output);
        result = bad[i];
        assert(mbedtls_platform_get_entropy(0, &bits, output, sizeof output) == PSA_ERROR_INSUFFICIENT_ENTROPY && !bits);
        for (unsigned j = 0; j < sizeof output; ++j) assert(!output[j]);
    }
    assert(calls == 5);
    puts("PASS driver contract: complete, partial, excessive, zero and error results; no entropy claim");
}
