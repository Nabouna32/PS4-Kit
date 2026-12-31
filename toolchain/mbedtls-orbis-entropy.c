// SPDX-License-Identifier: MIT
// Official TF-PSA-Crypto driver hook, using the ordinary Kit getrandom API.
// No fallback, seed injection, privileged module or success after a short read.
#include <psa/crypto_driver_random.h>
#include <psa/crypto.h>
#include <sys/random.h>
#include <limits.h>
#include <stdint.h>
#include <stddef.h>

int mbedtls_platform_get_entropy(psa_driver_get_entropy_flags_t flags,
                                 size_t *estimate_bits,
                                 unsigned char *output, size_t output_size)
{
    if (!estimate_bits)
        return PSA_ERROR_INVALID_ARGUMENT;
    *estimate_bits = 0;
    if (flags != PSA_DRIVER_GET_ENTROPY_FLAGS_NONE)
        return PSA_ERROR_NOT_SUPPORTED;
    if ((!output && output_size) || output_size > SIZE_MAX / 8 ||
        output_size > (size_t)SSIZE_MAX)
        return PSA_ERROR_INVALID_ARGUMENT;
    if (!output_size)
        return PSA_SUCCESS;
    const ssize_t count = getrandom(output, output_size, 0);
    if (count != (ssize_t)output_size) {
        // Never allow partial output to be mistaken for an entropy estimate.
        volatile unsigned char *bytes = output;
        for (size_t i = 0; i < output_size; ++i)
            bytes[i] = 0;
        return PSA_ERROR_INSUFFICIENT_ENTROPY;
    }
    *estimate_bits = output_size * 8;
    return PSA_SUCCESS;
}
