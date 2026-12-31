// SPDX-License-Identifier: MIT
// Adaptation explicitement réservée à l’ICD Mesa statique Orbis.
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <vulkan/vulkan_core.h>

#if defined(__ORBIS__)
_Static_assert(_SC_PHYS_PAGES == 121 && _SC_PAGESIZE == 47, "ABI Orbis sysconf");
#endif
extern size_t sceKernelGetDirectMemorySize(void);
extern long __real_sysconf(int);
extern PFN_vkVoidFunction __real_vk_icdGetInstanceProcAddr(VkInstance, const char *);

long __wrap_sysconf(int key)
{
    // Le libc statique peut interpréter le numéro Orbis _SC_PAGESIZE comme
    // une option POSIX différente. getpagesize() expose l'ABI mémoire Orbis.
    if (key == _SC_PAGESIZE) {
        const int saved = errno;
        const int size = getpagesize();
        if (size > 0) errno = saved;
        return size;
    }
    const long native = __real_sysconf(key);
    if (key != _SC_PHYS_PAGES || native > 0) return native;
    const int native_errno = errno;
    const long unit = getpagesize();
    long budget = native;
    if (unit == 16384) {
        const size_t direct = sceKernelGetDirectMemorySize();
        if (direct >= (size_t)unit && direct <= (size_t)LONG_MAX) {
            budget = (long)(direct / (size_t)unit);
            // Ce budget de l'application n’est pas une mesure de la RAM physique installée.
            fprintf(stderr, "PS4-Kit: Mesa direct-memory budget %ld pages (sysconf physical unavailable)\n", budget);
        }
    }
    errno = native_errno;
    return budget;
}

static VKAPI_ATTR VkResult VKAPI_CALL static_layers(uint32_t *count, VkLayerProperties *out)
{
    (void)out;
    if (count == NULL) return VK_ERROR_INITIALIZATION_FAILED;
    *count = 0;
    return VK_SUCCESS;
}

PFN_vkVoidFunction __wrap_vk_icdGetInstanceProcAddr(VkInstance instance, const char *name)
{
    // L’ICD lié statiquement ne possède pas de chargeur de couches externes.
    if (name != NULL && !strcmp(name, "vkEnumerateInstanceLayerProperties"))
        return (PFN_vkVoidFunction)static_layers;
    return __real_vk_icdGetInstanceProcAddr(instance, name);
}
