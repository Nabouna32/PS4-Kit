// Use the actual layer with deterministic host callbacks, no Vulkan driver or console.
#include "ps4_d3d9.cpp"
#include <cassert>
#include <string>

extern "C" void ps4_boot_trace(const char*) {}

static std::string calls;
static VkResult acquire_result, begin_result, submit_result, present_result;
static uint32_t image_to_acquire;
static unsigned char vertex_storage[2 * kVertexSlot];
static VkSemaphore signal_to_present;

static VkResult VKAPI_CALL wait_mock(VkDevice, uint32_t, const VkFence*, VkBool32, uint64_t)
{
    calls += 'w';
    return VK_SUCCESS;
}
static VkResult VKAPI_CALL pool_mock(VkDevice, VkCommandPool, VkCommandPoolResetFlags)
{
    calls += 'p';
    return VK_SUCCESS;
}
static VkResult VKAPI_CALL acquire_mock(VkDevice, VkSwapchainKHR, uint64_t, VkSemaphore, VkFence, uint32_t* image)
{
    calls += 'a';
    *image = image_to_acquire;
    return acquire_result;
}
static VkResult VKAPI_CALL begin_mock(VkCommandBuffer, const VkCommandBufferBeginInfo*)
{
    calls += 'b';
    return begin_result;
}
static VkResult VKAPI_CALL end_mock(VkCommandBuffer)
{
    calls += 'e';
    return VK_SUCCESS;
}
static void VKAPI_CALL render_begin_mock(VkCommandBuffer, const VkRenderPassBeginInfo*, VkSubpassContents) {}
static void VKAPI_CALL render_end_mock(VkCommandBuffer) {}
static VkResult VKAPI_CALL reset_mock(VkDevice, uint32_t, const VkFence*)
{
    calls += 'r';
    return VK_SUCCESS;
}
static VkResult VKAPI_CALL submit_mock(VkQueue, uint32_t, const VkSubmitInfo* submit, VkFence)
{
    calls += 's';
    assert(submit->signalSemaphoreCount == 1);
    signal_to_present = *submit->pSignalSemaphores;
    assert(signal_to_present == rendered_by_image[image_to_acquire]);
    return submit_result;
}
static VkResult VKAPI_CALL present_mock(VkQueue, const VkPresentInfoKHR* info)
{
    calls += 'x';
    assert(info->waitSemaphoreCount == 1 && *info->pWaitSemaphores == signal_to_present);
    assert(*info->pImageIndices == image_to_acquire);
    return present_result;
}

static void reset_test()
{
    calls.clear();
    acquire_result = begin_result = submit_result = present_result = VK_SUCCESS;
    presentation_ready = true;
    presentation_lost = false;
    frames[0] = {};
    frames[1] = {};
    draw_count = 0;
    draw_cursor = 0;
    frame_index = 0;
    image_to_acquire = 2;
}

int main()
{
    p_vkWaitForFences = wait_mock;
    p_vkResetCommandPool = pool_mock;
    p_vkAcquireNextImageKHR = acquire_mock;
    p_vkBeginCommandBuffer = begin_mock;
    p_vkEndCommandBuffer = end_mock;
    p_vkCmdBeginRenderPass = render_begin_mock;
    p_vkCmdEndRenderPass = render_end_mock;
    p_vkResetFences = reset_mock;
    p_vkQueueSubmit = submit_mock;
    p_vkQueuePresentKHR = present_mock;
    framebuffers.resize(3);
    int image_keys[3]{};
    for (auto& key : image_keys)
        rendered_by_image.push_back(reinterpret_cast<VkSemaphore>(&key));
    vertex_map = vertex_storage;

    auto* dev = &s_device;
    assert(D3D9_Present(dev) == D3DERR_INVALIDCALL && calls.empty());
    reset_test();
    acquire_result = VK_TIMEOUT;
    assert(D3D9_Present(dev) == D3DERR_WASSTILLDRAWING);
    assert(calls == "pa" && !frames[0].submitted && frame_index == 0);
    calls.clear();
    acquire_result = VK_SUCCESS;
    assert(D3D9_Present(dev) == D3D_OK && calls == "pabersx");
    assert(frames[0].submitted && frame_index == 1);

    // One image can be acquired by a different frame slot. Signal remains tied to that image.
    calls.clear();
    assert(D3D9_Present(dev) == D3D_OK && calls == "pabersx");
    assert(frame_index == 2);
    calls.clear();
    const RhwVertex tri[3]{};
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(calls == "w" && !frames[0].submitted && draw_count == 1);

    reset_test();
    acquire_result = VK_ERROR_OUT_OF_DATE_KHR;
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pa");
    assert(D3D9_TestCooperativeLevel(dev) == D3DERR_DEVICELOST);
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pa");

    reset_test();
    begin_result = VK_ERROR_OUT_OF_HOST_MEMORY;
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pab");
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pab");

    reset_test();
    submit_result = VK_ERROR_DEVICE_LOST;
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pabers");
    assert(!frames[0].submitted);
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pabers");

    reset_test();
    present_result = VK_ERROR_SURFACE_LOST_KHR;
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pabersx");
    assert(frames[0].submitted);
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST && calls == "pabersx");
}
