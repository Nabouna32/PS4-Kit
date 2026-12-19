/* SPDX-License-Identifier: MIT */
#ifndef ORBIS_MESA_BRIDGE_H
#define ORBIS_MESA_BRIDGE_H
#include "videoout.h"
#include <vulkan/vulkan_core.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KP_MESA_WIDTH 1920u
#define KP_MESA_HEIGHT 1080u
#define KP_MESA_TIMEOUT_NS UINT64_C(250000000)
/* Opaque native window token: exactly one physical display. */
#define KP_MESA_NATIVE_WINDOW ((uintptr_t)1)

/* Internal Mesa interfaces; callers must retain the native EGL surface
 * until its Vulkan resources have been destroyed. */
VkResult kp_mesa_open(void);
VkResult kp_mesa_present(const void *rgba, size_t bytes, size_t pitch,
                         PFN_vkWaitForFences wait, VkDevice device, VkFence fence);
VkResult kp_mesa_close(void);
/* A GPU resource could not be retired. Refuse all future native surfaces
 * in this process, even if the independent scanout allocation can be closed. */
void kp_mesa_quarantine(void);

#ifdef __cplusplus
}
#endif
#endif
