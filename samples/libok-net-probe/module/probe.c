// SPDX-License-Identifier: MIT
#include <stdint.h>

volatile uint32_t ps4kit_module_anchor = UINT32_C(0x4b495450);

__attribute__((visibility("default")))
uint32_t ps4kit_module_probe(uint32_t value)
{
    return value ^ UINT32_C(0x13579bdf);
}
