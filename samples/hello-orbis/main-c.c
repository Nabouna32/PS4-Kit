// SPDX-License-Identifier: MIT
#include <stdio.h>
#if !defined(__ORBIS__) || !defined(__clang__)
#error Expected the Orbis target and Clang
#endif
int main(void)
{
    return puts("Hello from PS4 Kit") < 0;
}
