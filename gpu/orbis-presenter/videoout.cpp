/* SPDX-License-Identifier: MIT */
#include "videoout.h"
#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>
#include <emmintrin.h>
#include <limits.h>
#include <errno.h>
#include <time.h>

namespace {

constexpr uint32_t width = 1920;
constexpr uint32_t height = 1080;
constexpr size_t alignment = 2u * 1024u * 1024u;

struct VideoOut {
    int32_t handle = -1;
    int32_t set = -1;
    off_t physical = 0;
    size_t bytes = 0;
    void *mapping = nullptr;
    bool allocated = false;
    bool mapping_uncertain = false;
};

VideoOut video;
kp_presenter presenter{};

int open_video(void *opaque)
{
    auto &v = *static_cast<VideoOut *>(opaque);
    if (v.handle >= 0)
        return KP_STATE;
    const int32_t handle =
        sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, nullptr);
    if (handle < 0)
        return handle;
    v.handle = handle;
    return 0;
}

int allocate_video(void *opaque, size_t frame_bytes, void *buffers[KP_BUFFER_COUNT])
{
    auto &v = *static_cast<VideoOut *>(opaque);
    if (v.allocated || frame_bytes != size_t(width) * height * 4u)
        return KP_INVALID;
    const size_t stride = (frame_bytes + alignment - 1) & ~(alignment - 1);
    v.bytes = stride * KP_BUFFER_COUNT;
    const size_t available = sceKernelGetDirectMemorySize();
    if (available < v.bytes || available > size_t(INT64_MAX))
        return KP_BACKEND;
    int32_t rc = sceKernelAllocateDirectMemory(
        0, static_cast<off_t>(available), v.bytes, alignment,
        ORBIS_KERNEL_WC_GARLIC, &v.physical);
    if (rc != 0)
        return rc < 0 ? rc : KP_BACKEND;
    v.allocated = true;
    rc = sceKernelMapDirectMemory(
        &v.mapping, v.bytes,
        ORBIS_KERNEL_PROT_CPU_RW | ORBIS_KERNEL_PROT_GPU_READ,
        0, v.physical, alignment);
    if (rc != 0) {
        v.mapping_uncertain = v.mapping != nullptr;
        return rc < 0 ? rc : KP_BACKEND;
    }
    if (!v.mapping)
        return KP_BACKEND;
    auto *base = static_cast<unsigned char *>(v.mapping);
    for (unsigned i = 0; i < KP_BUFFER_COUNT; ++i)
        buffers[i] = base + stride * i;
    return 0;
}

int register_video(void *opaque, uint32_t w, uint32_t h,
                   void *const buffers[KP_BUFFER_COUNT])
{
    auto &v = *static_cast<VideoOut *>(opaque);
    if (v.set >= 0 || w != width || h != height)
        return KP_STATE;
    OrbisVideoOutBufferAttribute attr{};
    sceVideoOutSetBufferAttribute(
        &attr, ORBIS_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8_SRGB,
        ORBIS_VIDEO_OUT_TILING_MODE_LINEAR, ORBIS_VIDEO_OUT_ASPECT_RATIO_16_9,
        w, h, w);
    const int32_t rc = sceVideoOutRegisterBuffers(v.handle, 0, buffers,
                                                   KP_BUFFER_COUNT, &attr);
    if (rc < 0)
        return rc;
    v.set = rc;
    return 0;
}

int status_video(void *opaque, kp_status *out)
{
    auto &v = *static_cast<VideoOut *>(opaque);
    OrbisVideoOutFlipStatus status{};
    const int32_t rc = sceVideoOutGetFlipStatus(v.handle, &status);
    if (rc != 0)
        return rc < 0 ? rc : KP_BACKEND;
    *out = {status.num, status.flipArg, status.currentBuffer,
            status.numFlipPending, status.numGpuFlipPending};
    return 0;
}

int publish_video(void *)
{
    // Order CPU stores to the write-combining scanout mapping before submit.
    // The target's cache/scanout coherency is a separate hardware gate.
    _mm_sfence();
    return 0;
}

int submit_video(void *opaque, int index, int64_t serial)
{
    auto &v = *static_cast<VideoOut *>(opaque);
    return sceVideoOutSubmitFlip(v.handle, static_cast<int32_t>(index),
                                 ORBIS_VIDEO_OUT_FLIP_VSYNC, serial);
}

int unregister_video(void *opaque)
{
    auto &v = *static_cast<VideoOut *>(opaque);
    const int32_t rc = sceVideoOutUnregisterBuffers(v.handle, v.set);
    if (rc != 0)
        return rc < 0 ? rc : KP_BACKEND;
    v.set = -1;
    return 0;
}

int close_video(void *opaque)
{
    auto &v = *static_cast<VideoOut *>(opaque);
    const int32_t rc = sceVideoOutClose(v.handle);
    if (rc != 0)
        return rc < 0 ? rc : KP_BACKEND;
    v.handle = -1;
    return 0;
}

int release_video(void *opaque)
{
    auto &v = *static_cast<VideoOut *>(opaque);
    if (v.handle >= 0 || v.set >= 0 || v.mapping_uncertain)
        return KP_STATE;
    if (v.mapping) {
        const int32_t rc = sceKernelMunmap(v.mapping, v.bytes);
        if (rc != 0)
            return rc < 0 ? rc : KP_BACKEND;
        v.mapping = nullptr;
    }
    if (v.allocated) {
        const int32_t rc = sceKernelReleaseDirectMemory(v.physical, v.bytes);
        if (rc != 0)
            return rc < 0 ? rc : KP_BACKEND;
        v.allocated = false;
    }
    v.bytes = 0;
    return 0;
}

int clock_video(void *, uint64_t *ns)
{
    timespec t{};
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return errno ? -errno : KP_BACKEND;
    if (t.tv_sec < 0 || t.tv_nsec < 0 || t.tv_nsec >= 1000000000L ||
        static_cast<uint64_t>(t.tv_sec) > (UINT64_MAX - uint64_t(t.tv_nsec)) / 1000000000u)
        return KP_STATE;
    *ns = static_cast<uint64_t>(t.tv_sec) * 1000000000u + uint64_t(t.tv_nsec);
    return 0;
}

int sleep_video(void *, uint32_t us)
{
    const int32_t rc = sceKernelUsleep(us);
    return rc == 0 ? 0 : (rc < 0 ? rc : KP_BACKEND);
}

const kp_backend ops = {
    open_video, allocate_video, register_video, status_video, publish_video,
    submit_video, unregister_video, close_video, release_video, clock_video, sleep_video
};
} // namespace

extern "C" enum kp_result kp_videoout_start(void)
{
    return kp_start(&presenter, &ops, &video, width, height);
}

extern "C" enum kp_result kp_videoout_poll(void)
{
    return kp_poll(&presenter);
}

extern "C" enum kp_result kp_videoout_wait(uint64_t timeout_ns)
{
    return kp_wait_display(&presenter, timeout_ns);
}

extern "C" enum kp_result kp_videoout_present(const void *rgba, size_t bytes,
                                               size_t pitch, kp_wait_gpu wait_gpu,
                                               void *gpu_user, uint64_t timeout_ns)
{
    return kp_present(&presenter, rgba, bytes, pitch, wait_gpu, gpu_user, timeout_ns);
}

extern "C" enum kp_result kp_videoout_stop(void)
{
    return kp_stop(&presenter);
}

extern "C" struct kp_error kp_videoout_error(void)
{
    return presenter.error;
}

extern "C" void kp_videoout_timing_arm(void)
{
    kp_timing_arm(&presenter);
}

extern "C" bool kp_videoout_timing_take(struct kp_timing *out)
{
    return kp_timing_take(&presenter, out);
}
