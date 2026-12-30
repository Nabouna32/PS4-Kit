// SPDX-License-Identifier: MIT
#include <stdint.h>

__attribute__((visibility("default"))) uint32_t ps4kit_module_probe(uint32_t value)
{
    return value ^ UINT32_C(0x13579bdf);
}
