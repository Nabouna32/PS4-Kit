// SPDX-License-Identifier: MIT
#include <cstdint>
#include "ps4_d3d12.h"

int main()
{
    ps4_d3d12_present_stats_t stats{};
    ps4_d3d12_present_stats(&stats);
    return 0;
}
