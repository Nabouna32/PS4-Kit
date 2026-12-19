/* SPDX-License-Identifier: MIT */
#include "mesa_bridge.h"
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static bool owned, failed, quarantined;

static VkResult report(enum kp_result result, const char *operation)
{
    if (result == KP_OK)
        return VK_SUCCESS;
    struct kp_error error = kp_videoout_error();
    fprintf(stderr, "Orbis VideoOut %s: result=%d operation=%d native=%d\n",
            operation, (int)result, (int)error.operation, error.code);
    return VK_ERROR_SURFACE_LOST_KHR;
}

VkResult kp_mesa_open(void)
{
    if (pthread_mutex_lock(&lock))
        return VK_ERROR_INITIALIZATION_FAILED;
    VkResult result = VK_ERROR_NATIVE_WINDOW_IN_USE_KHR;
    if (!owned && !quarantined) {
        owned = true;
        failed = false;
        enum kp_result native = kp_videoout_start();
        result = report(native, "open");
        if (native != KP_OK) {
            failed = true;
            if (report(kp_videoout_stop(), "open cleanup") == VK_SUCCESS)
                owned = false;
        }
    }
    pthread_mutex_unlock(&lock);
    return result;
}

struct gpu_wait {
    PFN_vkWaitForFences wait;
    VkDevice device;
    VkFence fence;
    VkResult result;
};

static int wait_gpu(void *opaque, uint64_t timeout)
{
    struct gpu_wait *gpu = opaque;
    gpu->result = gpu->wait(gpu->device, 1, &gpu->fence, VK_TRUE, timeout);
    if (gpu->result == VK_SUCCESS)
        return 0;
    return gpu->result == VK_TIMEOUT ? 1 : -1;
}

VkResult kp_mesa_present(const void *rgba, size_t bytes, size_t pitch,
                         PFN_vkWaitForFences wait, VkDevice device, VkFence fence)
{
    if (pthread_mutex_lock(&lock))
        return VK_ERROR_SURFACE_LOST_KHR;
    VkResult result = VK_ERROR_SURFACE_LOST_KHR;
    if (owned && !failed && !quarantined && wait && device && fence) {
        struct gpu_wait gpu = {wait, device, fence, VK_SUCCESS};
        enum kp_result native = kp_videoout_present(rgba, bytes, pitch, wait_gpu,
                                                    &gpu, KP_MESA_TIMEOUT_NS);
        result = report(native, "submit");
        if (result == VK_SUCCESS)
            result = report(kp_videoout_wait(KP_MESA_TIMEOUT_NS), "display");
        else if (gpu.result == VK_ERROR_DEVICE_LOST)
            result = gpu.result;
    }
    if (owned && result != VK_SUCCESS)
        failed = true;
    pthread_mutex_unlock(&lock);
    return result;
}

VkResult kp_mesa_close(void)
{
    if (pthread_mutex_lock(&lock))
        return VK_ERROR_SURFACE_LOST_KHR;
    VkResult result = VK_ERROR_SURFACE_LOST_KHR;
    if (owned) {
        enum kp_result native = kp_videoout_stop();
        if (native == KP_BUSY) {
            /* Pending display ownership is independent of the GPU image.
             * A finite wait is allowed; do not free on timeout. */
            enum kp_result waited = kp_videoout_wait(KP_MESA_TIMEOUT_NS);
            native = waited == KP_OK ? kp_videoout_stop() : waited;
        }
        result = report(native, "close");
        if (result == VK_SUCCESS) {
            owned = false;
            failed = false;
        } else {
            failed = true;
            quarantined = true;
        }
    }
    pthread_mutex_unlock(&lock);
    return result;
}

void kp_mesa_quarantine(void)
{
    if (pthread_mutex_lock(&lock))
        return;
    quarantined = true;
    failed = true;
    pthread_mutex_unlock(&lock);
}
