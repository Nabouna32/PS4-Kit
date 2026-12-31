// SPDX-License-Identifier: MIT
#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <unistd.h>
#include <vulkan/vulkan_core.h>

extern long __wrap_sysconf(int);
extern PFN_vkVoidFunction __wrap_vk_icdGetInstanceProcAddr(VkInstance, const char *);
static long native_phys = -1, page = 16384;
static size_t direct;
static unsigned queries;
long __real_sysconf(int key) {
    if (key == _SC_PHYS_PAGES) { errno = EIO; return native_phys; }
    if (key == _SC_PAGESIZE) { errno = ERANGE; return 200809; }
    return 17;
}
int getpagesize(void) { errno = EAGAIN; return (int)page; }
size_t sceKernelGetDirectMemorySize(void) { ++queries; errno = EAGAIN; return direct; }
static void sentinel(void) {}
PFN_vkVoidFunction __real_vk_icdGetInstanceProcAddr(VkInstance instance, const char *name) {
    (void)instance; (void)name; return sentinel;
}
int main(void) {
    errno = EIO;
    assert(__wrap_sysconf(_SC_PAGESIZE) == 16384 && errno == EIO);
    assert(__wrap_sysconf(_SC_OPEN_MAX) == 17 && !queries);
    assert(__wrap_sysconf(_SC_PHYS_PAGES) == -1 && errno == EIO);
    direct = 16383;
    assert(__wrap_sysconf(_SC_PHYS_PAGES) == -1 && errno == EIO);
    direct = (size_t)LONG_MAX + 1;
    assert(__wrap_sysconf(_SC_PHYS_PAGES) == -1);
    direct = 65536; page = 4096;
    assert(__wrap_sysconf(_SC_PHYS_PAGES) == -1);
    page = 16384;
    assert(__wrap_sysconf(_SC_PHYS_PAGES) == 4 && errno == EIO);
    unsigned before = queries; native_phys = 19;
    assert(__wrap_sysconf(_SC_PHYS_PAGES) == 19 && queries == before);
    assert(__wrap_vk_icdGetInstanceProcAddr(NULL, NULL) == sentinel);
    assert(__wrap_vk_icdGetInstanceProcAddr(NULL, "vkCreateInstance") == sentinel);
    PFN_vkEnumerateInstanceLayerProperties fn = (PFN_vkEnumerateInstanceLayerProperties)
        __wrap_vk_icdGetInstanceProcAddr(NULL, "vkEnumerateInstanceLayerProperties");
    uint32_t count = 4;
    VkLayerProperties property;
    assert(fn(NULL, NULL) == VK_ERROR_INITIALIZATION_FAILED);
    assert(fn(&count, NULL) == VK_SUCCESS && count == 0);
    count = 3;
    assert(fn(&count, &property) == VK_SUCCESS && count == 0);
}
