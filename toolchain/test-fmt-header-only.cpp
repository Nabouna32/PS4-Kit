/* SPDX-License-Identifier: MIT */
#include <fmt/format.h>
int main()
{
    return fmt::format("header-only {}", 12)=="header-only 12" ? 0 : 1;
}
