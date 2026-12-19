// SPDX-License-Identifier: MIT
#include <cstdio>
#include <string>

extern "C" const char* greeting(void);
static_assert(__clang_major__ == 22 && sizeof(wchar_t) == 2);

int main()
{
    thread_local std::string message{greeting()};
    return std::puts(message.c_str()) < 0;
}
