// SPDX-License-Identifier: MIT
#include <orbis/libkernel.h>

#ifdef __cplusplus
#include <type_traits>
static_assert(std::is_same_v<decltype(&sceKernelAvailableDirectMemorySize),
                            int32_t (*)(off_t, off_t, size_t, off_t*, size_t*)>);
static_assert(std::is_same_v<decltype(&sceKernelAvailableFlexibleMemorySize),
                            int32_t (*)(size_t*)>);
#else
_Static_assert(__builtin_types_compatible_p(__typeof__(&sceKernelAvailableDirectMemorySize),
                                            int32_t (*)(off_t, off_t, size_t, off_t*, size_t*)),
               "Direct memory outputs must be pointers");
_Static_assert(__builtin_types_compatible_p(__typeof__(&sceKernelAvailableFlexibleMemorySize),
                                            int32_t (*)(size_t*)),
               "Flexible memory output must be a pointer");
#endif

int main(int argc, char **argv)
{
    (void)argv;
    // Link-only witness; no allocation, mapping or console execution.
    if (argc == 2) {
        size_t free_size = 0;
        off_t start = 0;
        size_t total = sceKernelGetDirectMemorySize();
        int direct = sceKernelAvailableDirectMemorySize(0, (off_t)total, 16384, &start, &free_size);
        int flexible = sceKernelAvailableFlexibleMemorySize(&free_size);
        return direct || flexible;
    }
    return 0;
}
