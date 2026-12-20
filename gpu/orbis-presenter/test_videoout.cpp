/* SPDX-License-Identifier: MIT */
// The actual adapter and core are linked against a deterministic fake driver
// with signatures from the locked public OpenOrbis headers, never a console.
#include "videoout.h"
#ifdef KP_TEST_MESA_BRIDGE
#include "mesa_bridge.h"
#endif
#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>
#include <time.h>

namespace {
constexpr int handle = 7, set_id = 13;
constexpr unsigned width = 1920, height = 1080;
constexpr size_t row = width * 4, frame = row * height;
constexpr size_t pitch = row + 16, alignment = 2 * 1024 * 1024;
constexpr size_t slot = (frame + alignment - 1) & ~(alignment - 1);
struct Driver {
    OrbisVideoOutFlipStatus status{};
    int open_rc = handle, alloc_rc = 0, map_rc = 0, register_rc = set_id;
    int status_rc = 0, submit_rc = 0, unregister_rc = 0, close_rc = 0;
    int unmap_rc = 0, release_rc = 0, gpu_rc = 0, sleep_rc = 0;
    bool complete_on_sleep = false;
    unsigned sleeps = 0;
    bool opened = false, allocated = false, registered = false;
    bool change_on_gpu = false, status_fail_on_gpu = false, change_on_allocate = false;
    bool map_uncertain = false;
    int opens = 0, registrations = 0, submits = 0, unregisters = 0;
    int closes = 0, unmaps = 0, releases = 0, waits = 0;
    void *mapping = nullptr;
    void *buffers[2]{};
    int pending_index = 0;
    bool stall_blank = false;
    int64_t pending_serial = 0;
    uint64_t timeout = 0;
    std::vector<unsigned char> source;
    Driver() : source(pitch * height, 0xA7) {
        status.currentBuffer = -1;
        for (unsigned y = 0; y < height; ++y)
            std::fill_n(source.data() + pitch * y, row, static_cast<unsigned char>(y % 251));
    }
    ~Driver() {
        // Only fake host memory. The production adapter was deliberately not
        // permitted to release it in quarantine tests.
        std::free(mapping);
    }
} d;

int wait_gpu(void *, uint64_t timeout)
{
    ++d.waits;
    d.timeout = timeout;
    if (d.change_on_gpu) {
        d.status.flipArg = 123;
        ++d.status.num;
    }
    if (d.status_fail_on_gpu)
        d.status_rc = -65;
    d.source[0] = 0x5E; // prove the copy runs after this callback
    return d.gpu_rc;
}

kp_result present(uint64_t timeout = 1234567)
{
    return kp_videoout_present(d.source.data(), d.source.size(), pitch, wait_gpu,
                               nullptr, timeout);
}
void start()
{
    const int prior = d.registrations;
    assert(kp_videoout_start() == KP_OK);
    assert(d.opened && d.allocated && d.registered && d.registrations == prior + 1);
    assert(kp_videoout_start() == KP_INVALID);
}
void shown()
{
    ++d.status.num;
    d.status.flipArg = d.pending_serial;
    d.status.currentBuffer = static_cast<int32_t>(d.pending_index);
    d.status.numFlipPending = 0;
    d.status.numGpuFlipPending = 0;
}
void assert_untouched(unsigned index)
{
    auto *p = static_cast<unsigned char *>(d.buffers[index]);
    assert(std::all_of(p, p + frame, [](unsigned char x) { return x == 0xCC; }));
}
void finish()
{
    assert(kp_videoout_stop() == KP_OK);
    assert(!d.opened && !d.registered && !d.allocated && !d.mapping);
    assert(kp_videoout_stop() == KP_OK);
}
}

extern "C" int32_t sceVideoOutOpen(OrbisUserServiceUserId user, int32_t bus,
                                  int32_t index, const void *params)
{
    assert(user == ORBIS_VIDEO_USER_MAIN && bus == ORBIS_VIDEO_OUT_BUS_MAIN);
    assert(index == 0 && !params && !d.opened);
    ++d.opens;
    d.opened = d.open_rc >= 0;
    return d.open_rc;
}
extern "C" size_t sceKernelGetDirectMemorySize()
{
    return 1024u * 1024u * 1024u;
}
extern "C" int32_t sceKernelAllocateDirectMemory(off_t begin, off_t end, size_t bytes,
                                                 size_t align, int32_t type, off_t *out)
{
    assert(begin == 0 && end == static_cast<off_t>(sceKernelGetDirectMemorySize()));
    assert(bytes == slot * 2 && align == alignment && type == ORBIS_KERNEL_WC_GARLIC);
    assert(d.opened && !d.allocated);
    if (d.alloc_rc)
        return d.alloc_rc;
    d.allocated = true;
    *out = 2 * alignment;
    if (d.change_on_allocate) {
        ++d.status.num;
        d.status.flipArg = 555;
    }
    return 0;
}
extern "C" int32_t sceKernelMapDirectMemory(void **addr, size_t bytes, int32_t prot,
                                            int32_t flags, off_t phys, size_t align)
{
    assert(d.allocated && !d.mapping && bytes == slot * 2 && align == alignment);
    assert(prot == (ORBIS_KERNEL_PROT_CPU_RW | ORBIS_KERNEL_PROT_GPU_READ));
    assert(flags == 0 && phys == 2 * alignment);
    if (d.map_rc && !d.map_uncertain)
        return d.map_rc;
    assert(posix_memalign(&d.mapping, alignment, bytes) == 0);
    std::memset(d.mapping, 0xCC, bytes);
    *addr = d.mapping;
    return d.map_rc;
}
extern "C" void sceVideoOutSetBufferAttribute(void *attr, uint32_t format, uint32_t tiling,
                                               uint32_t aspect, uint32_t w, uint32_t h,
                                               uint32_t pixels)
{
    assert(format == ORBIS_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8_SRGB);
    assert(tiling == ORBIS_VIDEO_OUT_TILING_MODE_LINEAR && aspect == ORBIS_VIDEO_OUT_ASPECT_RATIO_16_9);
    assert(w == width && h == height && pixels == width);
    auto *a = static_cast<OrbisVideoOutBufferAttribute *>(attr);
    a->width = w;
    a->height = h;
    a->pixelPitch = pixels;
}
extern "C" int32_t sceVideoOutRegisterBuffers(int32_t h, int32_t start,
                                               void *const *buffers, int32_t count,
                                               const OrbisVideoOutBufferAttribute *attr)
{
    assert(h == handle && start == 0 && count == 2 && !d.registered);
    assert(attr->width == width && attr->height == height && attr->pixelPitch == width);
    assert(buffers[0] == d.mapping && buffers[1] == static_cast<char *>(d.mapping) + slot);
    ++d.registrations;
    std::copy_n(buffers, 2, d.buffers);
    // Model an ambiguous failure as a registration which DID take effect.
    d.registered = true;
    return d.register_rc;
}
extern "C" int32_t sceVideoOutGetFlipStatus(int32_t h, OrbisVideoOutFlipStatus *status)
{
    assert(h == handle && d.opened);
    if (d.status_rc)
        return d.status_rc;
    *status = d.status;
    return 0;
}
extern "C" int32_t sceVideoOutSubmitFlip(int32_t h, int32_t index, uint32_t mode, int64_t serial)
{
    assert(h == handle && d.registered && mode == ORBIS_VIDEO_OUT_FLIP_VSYNC);
    assert(index >= -1 && index < 2 && index != d.status.currentBuffer);
    assert(!d.status.numFlipPending && !d.status.numGpuFlipPending);
    ++d.submits;
    d.pending_index = index;
    d.pending_serial = serial;
    // Even an error may have queued the frame.
    d.status.numFlipPending = 1;
    return d.submit_rc;
}
extern "C" int32_t sceVideoOutUnregisterBuffers(int32_t h, int set)
{
    assert(h == handle && set == set_id && d.registered);
    assert(d.status.numFlipPending == 0 && d.status.numGpuFlipPending == 0);
    ++d.unregisters;
    if (!d.unregister_rc)
        d.registered = false;
    return d.unregister_rc;
}
extern "C" int32_t sceVideoOutClose(int32_t h)
{
    assert(h == handle && d.opened && !d.registered);
    ++d.closes;
    if (!d.close_rc)
        d.opened = false;
    return d.close_rc;
}
extern "C" int32_t sceKernelMunmap(void *address, size_t bytes)
{
    assert(address == d.mapping && bytes == slot * 2 && !d.opened && !d.registered);
    ++d.unmaps;
    if (!d.unmap_rc) {
        std::free(d.mapping);
        d.mapping = nullptr;
    }
    return d.unmap_rc;
}
extern "C" int32_t sceKernelReleaseDirectMemory(off_t phys, size_t bytes)
{
    assert(d.allocated && !d.mapping && !d.opened && !d.registered);
    assert(phys == 2 * alignment && bytes == slot * 2);
    ++d.releases;
    if (!d.release_rc)
        d.allocated = false;
    return d.release_rc;
}

extern "C" int32_t sceKernelUsleep(uint32_t us)
{
    assert(us > 0 && us <= 1000);
    if (d.pending_index == -1 && !d.stall_blank) {
        shown();
        return 0;
    }
    ++d.sleeps;
    if (d.sleep_rc)
        return d.sleep_rc;
    timespec t{0, static_cast<long>(us) * 1000};
    assert(nanosleep(&t, nullptr) == 0);
    if (d.complete_on_sleep)
        shown();
    return 0;
}

#ifdef KP_TEST_MESA_BRIDGE
static VKAPI_ATTR VkResult VKAPI_CALL mesa_wait(VkDevice device, uint32_t count,
                                                const VkFence *fences,
                                                VkBool32 all, uint64_t timeout)
{
    assert(device && count == 1 && fences && fences[0] && all);
    assert(timeout == KP_MESA_TIMEOUT_NS);
    const int result = wait_gpu(nullptr, timeout);
    if (result > 0)
        return VK_TIMEOUT;
    if (result < 0)
        return VK_ERROR_DEVICE_LOST;
    return VK_SUCCESS;
}

static VkResult mesa_present(size_t stride = pitch)
{
    return kp_mesa_present(d.source.data(), d.source.size(), stride, mesa_wait,
                            (VkDevice)(uintptr_t)1, (VkFence)(uintptr_t)1);
}

static bool test_mesa(std::string_view test)
{
    if (!test.starts_with("mesa-"))
        return false;
    const bool deferred = test.starts_with("mesa-deferred-");
    if (deferred)
        assert(setenv("PS4_KIT_PRESENT_DEFER_CONFIRM", "1", 1) == 0);
    else
        assert(unsetenv("PS4_KIT_PRESENT_DEFER_CONFIRM") == 0);
    if (test == "mesa-copy-timing")
        assert(setenv("PS4_KIT_PRESENT_TIMING", "1", 1) == 0);
    else
        assert(unsetenv("PS4_KIT_PRESENT_TIMING") == 0);
    assert(kp_mesa_open() == VK_SUCCESS);
    assert(kp_mesa_open() == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR);
    assert(d.opens == 1);
    d.complete_on_sleep = true;
    if (test == "mesa-copy-timing") {
        for (unsigned i = 0; i < 60; ++i)
            assert(mesa_present(i < 42 ? row : pitch) == VK_SUCCESS);
    } else if (test == "mesa-deferred-success") {
        assert(mesa_present() == VK_SUCCESS);
        assert(d.sleeps == 0 && d.submits == 1 && d.waits == 1);
        assert(d.status.currentBuffer == -1 && d.status.numFlipPending == 1);
        assert_untouched(1);
        shown();
        assert(mesa_present() == VK_SUCCESS);
        assert(d.sleeps == 0 && d.submits == 2 && d.waits == 2);
        assert(d.status.currentBuffer == 0 && d.status.flipArg == 1);
        assert(d.pending_index == 1);
        // Close must drain the still-pending second image and the blank.
    } else if (test == "mesa-deferred-timeout" || test == "mesa-deferred-close-timeout") {
        d.complete_on_sleep = false;
        assert(mesa_present() == VK_SUCCESS);
        assert(d.sleeps == 0 && d.submits == 1 && d.waits == 1);
        if (test == "mesa-deferred-timeout") {
            assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR);
            assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR);
            assert(d.submits == 1 && d.waits == 1);
            assert_untouched(1);
        } else {
            assert(kp_mesa_close() == VK_ERROR_SURFACE_LOST_KHR);
            assert(d.releases == 0 && d.unregisters == 0 && d.closes == 0);
            assert(d.submits == 1);
            assert(kp_mesa_open() == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR);
            return true;
        }
        shown();
        d.complete_on_sleep = true;
    } else if (test == "mesa-success") {
        assert(mesa_present() == VK_SUCCESS);
        assert(d.submits == 1 && d.waits == 1);
        assert(d.status.currentBuffer == 0 && d.status.flipArg == 1);
        assert(mesa_present() == VK_SUCCESS);
        assert(d.status.currentBuffer == 1 && d.status.flipArg == 2);
    } else if (test == "mesa-gpu-timeout" || test == "mesa-device-lost") {
        d.gpu_rc = test == "mesa-gpu-timeout" ? 1 : -1;
        assert(mesa_present() == (d.gpu_rc > 0 ? VK_ERROR_SURFACE_LOST_KHR : VK_ERROR_DEVICE_LOST));
        assert(d.submits == 0 && d.waits == 1);
        assert_untouched(0);
        d.gpu_rc = 0;
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR && d.waits == 1);
    } else if (test == "mesa-status-error") {
        d.status_rc = -65;
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR);
        assert(d.submits == 0);
        assert_untouched(0);
        d.status_rc = 0;
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR);
    } else if (test == "mesa-submit-error") {
        d.submit_rc = -77;
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR);
        assert(d.submits == 1);
        shown();
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR && d.submits == 1);
    } else if (test == "mesa-display-timeout") {
        d.complete_on_sleep = false;
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR);
        assert(d.submits == 1 && d.waits == 1);
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR && d.submits == 1);
        shown();
    } else if (test == "mesa-close-error") {
        d.unregister_rc = -91;
        assert(kp_mesa_close() == VK_ERROR_SURFACE_LOST_KHR);
        assert(d.closes == 0 && d.releases == 0);
        assert(kp_mesa_open() == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR);
        d.unregister_rc = 0;
        assert(kp_mesa_close() == VK_SUCCESS);
        assert(kp_mesa_open() == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR);
        return true;
    } else if (test == "mesa-quarantine") {
        kp_mesa_quarantine();
        assert(mesa_present() == VK_ERROR_SURFACE_LOST_KHR && d.submits == 0);
        assert(kp_mesa_close() == VK_SUCCESS);
        assert(kp_mesa_open() == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR);
        return true;
    } else {
        return false;
    }
    assert(kp_mesa_close() == VK_SUCCESS);
    if (test == "mesa-success" || test == "mesa-deferred-success")
        assert(d.status.currentBuffer == -1 && d.status.flipArg == 3);
    assert(!d.opened && !d.registered && !d.allocated);
    return true;
}
#endif

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string_view test(argv[1]);
#ifdef KP_TEST_MESA_BRIDGE
    if (test_mesa(test)) {
        std::printf("PASS %s\n", argv[1]);
        return 0;
    }
#endif
    if (test == "blank-timeout" || test == "blank-error") {
        start();
        assert(present() == KP_OK);
        shown();
        d.stall_blank = true;
        if (test == "blank-error")
            d.submit_rc = -77;
        assert(kp_videoout_stop() == (d.submit_rc ? KP_BACKEND : KP_TIMEOUT));
        assert(d.pending_index == -1 && d.pending_serial == 2);
        assert(d.unregisters == 0 && d.closes == 0 && d.allocated);
        shown();
        finish();
        assert(d.submits == 2);
    } else if (test == "compact-rgba") {
        start();
        d.source.resize(frame);
        for (size_t i = 0; i < frame; ++i)
            d.source[i] = static_cast<unsigned char>(i % 251);
        assert(kp_videoout_present(d.source.data(), frame - 1, row, wait_gpu,
                                   nullptr, 1234567) == KP_INVALID);
        assert(d.waits == 0 && d.submits == 0);
        assert_untouched(0);
        assert(kp_videoout_present(d.source.data(), frame, row, wait_gpu,
                                   nullptr, 1234567) == KP_OK);
        auto *dst = static_cast<unsigned char *>(d.buffers[0]);
        assert(d.waits == 1 && d.submits == 1 && dst[0] == 0x5E);
        assert(std::memcmp(dst, d.source.data(), frame) == 0 && dst[frame] == 0xCC);
        assert_untouched(1);
        shown();
        finish();
    } else if (test == "fifo") {
        start();
        assert(present() == KP_OK && d.submits == 1 && d.waits == 1);
        assert(d.timeout == 1234567 && d.pending_index == 0 && d.pending_serial == 1);
        auto *a = static_cast<unsigned char *>(d.buffers[0]);
        for (unsigned y = 0; y < height; ++y)
            assert(std::memcmp(a + row * y, d.source.data() + pitch * y, row) == 0);
        assert(a[0] == 0x5E && a[frame] == 0xCC);
        assert_untouched(1);
        d.status.numFlipPending = 0;
        assert(kp_videoout_poll() == KP_BUSY && present() == KP_BUSY);
        assert(d.waits == 1 && d.submits == 1);
        shown();
        d.status.numGpuFlipPending = 1;
        assert(kp_videoout_poll() == KP_BUSY);
        d.status.numGpuFlipPending = 0;
        assert(kp_videoout_poll() == KP_OK);
        std::fill(d.source.begin(), d.source.end(), 0xA1);
        assert(present() == KP_OK && d.pending_index == 1 && d.pending_serial == 2);
        assert(a[1] == 0);
        shown();
        assert(present() == KP_OK && d.pending_index == 0 && d.pending_serial == 3);
        shown();
        finish();
        d.status.currentBuffer = -1;
        start();
        finish();
    } else if (test == "display-timeout" || test == "display-complete" ||
               test == "sleep-error") {
        start();
        assert(present() == KP_OK);
        if (test == "display-complete") d.complete_on_sleep = true;
        if (test == "sleep-error") d.sleep_rc = -89;
        assert(kp_videoout_wait(UINT64_MAX) == KP_INVALID);
        assert(kp_videoout_wait(0) == KP_TIMEOUT && d.sleeps == 0);
        const auto result = kp_videoout_wait(20000000);
        assert(d.sleeps > 0 && d.submits == 1);
        assert_untouched(1);
        if (test == "display-complete") {
            assert(result == KP_OK);
        } else {
            assert(result == (test == "sleep-error" ? KP_BACKEND : KP_TIMEOUT));
            assert(kp_videoout_error().operation ==
                   (test == "sleep-error" ? KP_OP_SLEEP : KP_OP_DISPLAY_WAIT));
            assert(present() == KP_BUSY && d.submits == 1);
            shown();
        }
        finish();
    } else if (test == "gpu-error" || test == "gpu-timeout") {
        start();
        d.gpu_rc = test == "gpu-error" ? -41 : 1;
        assert(present() == (d.gpu_rc < 0 ? KP_GPU : KP_TIMEOUT));
        assert(kp_videoout_error().operation == KP_OP_GPU_WAIT);
        assert(kp_videoout_error().code == d.gpu_rc && d.submits == 0);
        assert_untouched(0);
        finish();
    } else if (test == "status-error" || test == "status-after-gpu") {
        start();
        if (test == "status-error") d.status_rc = -65;
        else d.status_fail_on_gpu = true;
        assert(present() == KP_BACKEND && kp_videoout_error().operation == KP_OP_STATUS);
        assert(d.submits == 0);
        assert_untouched(0);
        d.status_rc = 0;
        finish();
    } else if (test == "foreign-flip") {
        start();
        d.change_on_gpu = true;
        assert(present() == KP_STATE && d.submits == 0);
        assert_untouched(0);
        assert(present() == KP_STATE);
        finish();
    } else if (test == "wrong-index" || test == "wrong-serial" || test == "count-gap") {
        start();
        assert(present() == KP_OK);
        shown();
        if (test == "wrong-index") d.status.currentBuffer = 1;
        else if (test == "wrong-serial") d.status.flipArg += 1;
        else ++d.status.num;
        assert(kp_videoout_poll() == KP_STATE && present() == KP_STATE);
        assert(d.submits == 1);
        assert_untouched(1);
        finish();
    } else if (test == "submit-error") {
        start();
        d.submit_rc = -77;
        assert(present() == KP_BACKEND && kp_videoout_error().operation == KP_OP_SUBMIT);
        assert(present() == KP_STATE && d.submits == 1);
        assert(kp_videoout_stop() == KP_BUSY && d.unregisters == 0);
        shown();
        d.unregister_rc = -81;
        assert(kp_videoout_stop() == KP_BACKEND);
        assert(kp_videoout_error().operation == KP_OP_UNREGISTER);
        assert(d.closes == 0 && d.unmaps == 0 && d.releases == 0);
        d.unregister_rc = 0;
        finish();
    } else if (test == "drain") {
        start();
        assert(present() == KP_OK);
        d.status.numFlipPending = 0;
        assert(kp_videoout_stop() == KP_BUSY && d.unregisters == 0);
        assert(present() == KP_STATE && d.submits == 1);
        shown();
        finish();
    } else if (test == "close-error") {
        start();
        d.close_rc = -82;
        assert(kp_videoout_stop() == KP_BACKEND && d.unregisters == 1);
        assert(!d.registered && d.unmaps == 0 && d.releases == 0);
        assert(kp_videoout_error().operation == KP_OP_CLOSE);
        d.close_rc = 0;
        finish();
        assert(d.unregisters == 1 && d.closes == 2);
    } else if (test == "unmap-error" || test == "release-error") {
        start();
        if (test == "unmap-error") d.unmap_rc = -83;
        else d.release_rc = -84;
        assert(kp_videoout_stop() == KP_BACKEND);
        assert(kp_videoout_error().operation == KP_OP_RELEASE);
        assert(!d.opened && !d.registered && d.allocated);
        d.unmap_rc = d.release_rc = 0;
        finish();
        assert(d.unmaps == (test == "unmap-error" ? 2 : 1));
    } else if (test == "open-error" || test == "allocate-error" || test == "map-error") {
        if (test == "open-error") d.open_rc = -85;
        if (test == "allocate-error") d.alloc_rc = -86;
        if (test == "map-error") d.map_rc = -87;
        assert(kp_videoout_start() == KP_BACKEND && d.registrations == 0);
        finish();
    } else if (test == "map-uncertain") {
        d.map_rc = -87;
        d.map_uncertain = true;
        assert(kp_videoout_start() == KP_BACKEND && d.registrations == 0);
        assert(kp_videoout_stop() == KP_BACKEND && d.allocated);
        assert(d.closes == 1 && d.unmaps == 0 && d.releases == 0);
        assert(kp_videoout_start() == KP_INVALID);
    } else if (test == "register-error") {
        d.register_rc = -88;
        assert(kp_videoout_start() == KP_BACKEND);
        assert(kp_videoout_error().operation == KP_OP_REGISTER);
        assert(kp_videoout_stop() == KP_STATE && kp_videoout_start() == KP_INVALID);
        assert(d.unregisters == 0 && d.closes == 0 && d.unmaps == 0 && d.releases == 0);
    } else if (test == "initial-owner" || test == "initial-other-owner" ||
               test == "initial-pending") {
        if (test == "initial-owner") d.status.currentBuffer = 0;
        if (test == "initial-other-owner") d.status.currentBuffer = 3;
        if (test == "initial-pending") d.status.numFlipPending = 1;
        assert(kp_videoout_start() == KP_STATE && !d.allocated && d.registrations == 0);
        finish();
    } else if (test == "owner-race") {
        d.change_on_allocate = true;
        assert(kp_videoout_start() == KP_STATE && d.allocated && d.registrations == 0);
        finish();
    } else if (test == "invalid-source") {
        start();
        assert(kp_videoout_present(d.source.data(), frame - 1, row, wait_gpu, nullptr, 0) == KP_INVALID);
        assert(kp_videoout_present(d.source.data(), d.source.size(), row - 1, wait_gpu, nullptr, 0) == KP_INVALID);
        assert(kp_videoout_present(d.source.data(), SIZE_MAX, SIZE_MAX, wait_gpu, nullptr, 0) == KP_INVALID);
        assert(kp_videoout_present(d.buffers[0], frame, row, wait_gpu, nullptr, 0) == KP_INVALID);
        assert(kp_videoout_present(d.source.data(), d.source.size(), pitch, wait_gpu, nullptr, UINT64_MAX) == KP_INVALID);
        assert(d.waits == 0 && d.submits == 0);
        assert_untouched(0);
        finish();
    } else if (test == "status-during-stop") {
        start();
        d.status_rc = -67;
        assert(kp_videoout_stop() == KP_BACKEND && d.unregisters == 0 && d.closes == 0);
        d.status_rc = 0;
        finish();
    } else if (test == "serial-limit") {
        d.status.flipArg = INT64_MAX;
        start();
        assert(present() == KP_STATE && d.waits == 0 && d.submits == 0);
        finish();
    } else {
        return 2;
    }
    std::printf("PASS %s\n", argv[1]);
}
