/* SPDX-License-Identifier: MIT */
#include "mesa_bridge.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static bool owned, failed, quarantined;
static bool profile_timing;
static bool defer_display, awaiting_display;
static unsigned timing_frames, compact_frames;
static uint64_t max_compact_copy, max_padded_copy;
static uint64_t previous_confirm, max_gpu, max_copy, max_submit, max_confirm, max_interval;
static uint64_t interval_gpu, interval_copy, interval_submit, interval_confirm;

static uint64_t max_ns(uint64_t a, uint64_t b) { return a > b ? a : b; }

static unsigned long long us(uint64_t ns) { return (unsigned long long)(ns / 1000u); }

static void clear_timing_window(void)
{
    timing_frames = compact_frames = 0;
    max_compact_copy = max_padded_copy = 0;
    max_gpu = max_copy = max_submit = max_confirm = max_interval = 0;
    interval_gpu = interval_copy = interval_submit = interval_confirm = 0;
}

static void reset_timing(void)
{
    previous_confirm = 0;
    clear_timing_window();
}

static void log_timing(void)
{
    struct kp_timing t;
    if (!kp_videoout_timing_take(&t)) {
        reset_timing();
        return;
    }
    const uint64_t end = t.ns[KP_T_CONFIRMED];
    if (previous_confirm && end < previous_confirm)
        reset_timing();
    const uint64_t gpu = t.ns[KP_T_GPU_END] - t.ns[KP_T_GPU_BEGIN];
    const uint64_t copy = t.ns[KP_T_COPY_END] - t.ns[KP_T_COPY_BEGIN];
    const uint64_t submit = t.ns[KP_T_SUBMITTED] - t.ns[KP_T_COPY_END];
    const uint64_t confirm = end - t.ns[KP_T_SUBMITTED];
    max_gpu = max_ns(max_gpu, gpu);
    max_copy = max_ns(max_copy, copy);
    if (t.compact_rgba) {
        ++compact_frames;
        max_compact_copy = max_ns(max_compact_copy, copy);
    } else {
        max_padded_copy = max_ns(max_padded_copy, copy);
    }
    max_submit = max_ns(max_submit, submit);
    max_confirm = max_ns(max_confirm, confirm);
    if (previous_confirm && end - previous_confirm > max_interval) {
        max_interval = end - previous_confirm;
        interval_gpu = gpu;
        interval_copy = copy;
        interval_submit = submit;
        interval_confirm = confirm;
    }
    previous_confirm = end;
    if (++timing_frames != 60)
        return;
    fprintf(stderr, "Orbis VideoOut timing: frames=%u serial=%lld end_us=%llu "
            "gpu_max_us=%llu copy_max_us=%llu submit_max_us=%llu "
            "confirm_max_us=%llu interval_max_us=%llu "
            "interval_gpu_us=%llu interval_copy_us=%llu interval_submit_us=%llu interval_confirm_us=%llu "
            "compact_frames=%u padded_frames=%u compact_max_us=%llu padded_max_us=%llu\n",
            timing_frames, (long long)t.serial, us(end), us(max_gpu), us(max_copy),
            us(max_submit), us(max_confirm), us(max_interval), us(interval_gpu),
            us(interval_copy), us(interval_submit), us(interval_confirm), compact_frames,
            timing_frames - compact_frames, us(max_compact_copy), us(max_padded_copy));
    clear_timing_window();
}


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
#ifndef PS4_KIT_RELEASE
        const char *profile = getenv("PS4_KIT_PRESENT_TIMING");
        profile_timing = profile && strcmp(profile, "1") == 0;
#endif
        const char *deferred = getenv("PS4_KIT_PRESENT_DEFER_CONFIRM");
        defer_display = deferred && strcmp(deferred, "1") == 0;
        awaiting_display = false;
        reset_timing();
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

static VkResult confirm_display(void)
{
    VkResult result = report(kp_videoout_wait(KP_MESA_TIMEOUT_NS), "display");
    if (result == VK_SUCCESS) {
        awaiting_display = false;
        if (profile_timing)
            log_timing();
    }
    return result;
}

VkResult kp_mesa_present(const void *rgba, size_t bytes, size_t pitch,
                         PFN_vkWaitForFences wait, VkDevice device, VkFence fence)
{
    if (pthread_mutex_lock(&lock))
        return VK_ERROR_SURFACE_LOST_KHR;
    VkResult result = VK_ERROR_SURFACE_LOST_KHR;
    if (owned && !failed && !quarantined && wait && device && fence) {
        // Confirm the prior flip before arming another sample or writing any slot.
        result = awaiting_display ? confirm_display() : VK_SUCCESS;
        if (result == VK_SUCCESS) {
            struct gpu_wait gpu = {wait, device, fence, VK_SUCCESS};
            if (profile_timing)
                kp_videoout_timing_arm();
            enum kp_result native = kp_videoout_present(rgba, bytes, pitch, wait_gpu,
                                                        &gpu, KP_MESA_TIMEOUT_NS);
            result = report(native, "submit");
            if (result == VK_SUCCESS) {
                // Source readback is complete. VideoOut scans separate registered memory.
                awaiting_display = true;
                if (!defer_display)
                    result = confirm_display();
            } else if (gpu.result == VK_ERROR_DEVICE_LOST) {
                result = gpu.result;
            }
        }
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
            awaiting_display = false;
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
