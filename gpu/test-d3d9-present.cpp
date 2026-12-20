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
static std::vector<VkDescriptorSet> drawn_textures;
static VkDescriptorSet current_texture;
static VkPipeline current_pipeline;
static std::vector<VkPipeline> drawn_pipelines;
static unsigned actual_variants;
static int pipeline_keys[BlendCount];
static bool fail_pipeline_creation;
static unsigned destroyed_pipelines;
static VkRect2D current_scissor;
static unsigned scissor_calls;
static std::vector<VkRect2D> drawn_scissors;
static std::vector<VkImage> transitioned_images;
static void VKAPI_CALL barrier_mock(VkCommandBuffer, VkPipelineStageFlags src, VkPipelineStageFlags dst,
                                    VkDependencyFlags, uint32_t memory_count, const VkMemoryBarrier*,
                                    uint32_t buffer_count, const VkBufferMemoryBarrier*,
                                    uint32_t count, const VkImageMemoryBarrier* barriers)
{
    assert(src == VK_PIPELINE_STAGE_HOST_BIT && dst == VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    assert(!memory_count && !buffer_count && count == 1);
    const auto& b = barriers[0];
    assert(b.srcAccessMask == VK_ACCESS_HOST_WRITE_BIT && b.dstAccessMask == VK_ACCESS_SHADER_READ_BIT);
    assert(b.oldLayout == VK_IMAGE_LAYOUT_PREINITIALIZED);
    assert(b.newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    assert(b.srcQueueFamilyIndex == VK_QUEUE_FAMILY_IGNORED && b.dstQueueFamilyIndex == VK_QUEUE_FAMILY_IGNORED);
    assert(b.subresourceRange.aspectMask == VK_IMAGE_ASPECT_COLOR_BIT);
    assert(b.subresourceRange.baseMipLevel == 0 && b.subresourceRange.levelCount == 1);
    assert(b.subresourceRange.baseArrayLayer == 0 && b.subresourceRange.layerCount == 1);
    assert(!calls.empty() && (calls.back() == 'b' || calls.back() == 't'));
    calls += 't';
    transitioned_images.push_back(b.image);
}

static void VKAPI_CALL bind_pipeline_mock(VkCommandBuffer, VkPipelineBindPoint, VkPipeline pipeline) {
    current_pipeline = pipeline;
}

static VkResult VKAPI_CALL create_pipelines_mock(VkDevice, VkPipelineCache, uint32_t count,
                                                const VkGraphicsPipelineCreateInfo* infos,
                                                const VkAllocationCallbacks*, VkPipeline* output) {
    actual_variants = count;
    for (unsigned i = 0; i < count; ++i) {
        const auto* colors = infos[i].pColorBlendState;
        assert(colors->attachmentCount == 1);
        const auto& state = colors->pAttachments[0];
        assert(bool(state.blendEnable) == (i != Replace));
        assert(state.srcColorBlendFactor == (i & SourceAlpha ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE));
        assert(state.dstColorBlendFactor == (i & DestInverseAlpha ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ZERO));
        assert(state.colorBlendOp == VK_BLEND_OP_ADD);
        assert(state.srcAlphaBlendFactor == state.srcColorBlendFactor &&
               state.dstAlphaBlendFactor == state.dstColorBlendFactor && state.alphaBlendOp == state.colorBlendOp);
        output[i] = reinterpret_cast<VkPipeline>(&pipeline_keys[i]);
        if (fail_pipeline_creation)
            return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    return VK_SUCCESS;
}

static void VKAPI_CALL destroy_pipeline_mock(VkDevice, VkPipeline p, const VkAllocationCallbacks*) {
    assert(p == reinterpret_cast<VkPipeline>(&pipeline_keys[0]));
    ++destroyed_pipelines;
}
static void VKAPI_CALL push_mock(VkCommandBuffer, VkPipelineLayout, VkShaderStageFlags, uint32_t,
                                uint32_t, const void*) {}
static void VKAPI_CALL bind_descriptor_mock(VkCommandBuffer, VkPipelineBindPoint, VkPipelineLayout,
                                             uint32_t, uint32_t count, const VkDescriptorSet* sets,
                                             uint32_t, const uint32_t*)
{
    assert(count == 1);
    current_texture = sets[0];
}
static void VKAPI_CALL viewport_mock(VkCommandBuffer, uint32_t, uint32_t, const VkViewport*) {}
static void VKAPI_CALL scissor_mock(VkCommandBuffer, uint32_t first, uint32_t count,
                                    const VkRect2D* rect) {
    assert(first == 0 && count == 1);
    current_scissor = *rect;
    ++scissor_calls;
}
static void VKAPI_CALL buffers_mock(VkCommandBuffer, uint32_t, uint32_t, const VkBuffer*,
                                   const VkDeviceSize*) {}
static void VKAPI_CALL draw_mock(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t)
{
    drawn_textures.push_back(current_texture);
    drawn_pipelines.push_back(current_pipeline);
    drawn_scissors.push_back(current_scissor);
}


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
    drawn_textures.clear();
    drawn_pipelines.clear();
    current_pipeline = VK_NULL_HANDLE;
    blend_enabled = false;
    blend_factors = Replace;
    drawn_scissors.clear();
    scissor_calls = 0;
    scissor_enabled = false;
    scissor_rect = kFullScissor;
    transitioned_images.clear();
    current_texture = VK_NULL_HANDLE;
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

static std::string texture_calls;
static unsigned char texture_pixels[64];
static int texture_image, texture_memory;
static bool coherent_memory, valid_pitch;
static VkComponentMapping texture_view_components;
static VkResult VKAPI_CALL create_image_mock(VkDevice, const VkImageCreateInfo* info,
                                             const VkAllocationCallbacks*, VkImage* image)
{
    assert(info->extent.width == 2 && info->extent.height == 2);
    texture_calls += 'i';
    *image = reinterpret_cast<VkImage>(&texture_image);
    return VK_SUCCESS;
}
static void VKAPI_CALL texture_requirements_mock(VkDevice, VkImage, VkMemoryRequirements* req)
{
    *req = {sizeof(texture_pixels), 1, 1};
}
static void VKAPI_CALL memory_properties_mock(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties* props)
{
    *props = {};
    props->memoryTypeCount = 1;
    props->memoryTypes[0].propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
        (coherent_memory ? VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : 0);
}
static VkResult VKAPI_CALL texture_allocate_mock(VkDevice, const VkMemoryAllocateInfo* info,
                                                  const VkAllocationCallbacks*, VkDeviceMemory* mem)
{
    assert(info->memoryTypeIndex == 0);
    texture_calls += 'a';
    *mem = reinterpret_cast<VkDeviceMemory>(&texture_memory);
    return VK_SUCCESS;
}
static VkResult VKAPI_CALL texture_bind_mock(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize)
{
    texture_calls += 'b';
    return VK_SUCCESS;
}
static void VKAPI_CALL texture_layout_mock(VkDevice, VkImage, const VkImageSubresource*, VkSubresourceLayout* layout)
{
    *layout = {4, 32, valid_pitch ? 12u : 7u, 0, 0};
}
static VkResult VKAPI_CALL texture_map_mock(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize,
                                             VkMemoryMapFlags, void** out)
{
    texture_calls += 'm';
    *out = texture_pixels;
    return VK_SUCCESS;
}
static void VKAPI_CALL texture_unmap_mock(VkDevice, VkDeviceMemory)
{
    texture_calls += 'u';
}
static VkResult VKAPI_CALL texture_view_fail(VkDevice, const VkImageViewCreateInfo* info,
                                             const VkAllocationCallbacks*, VkImageView* out)
{
    texture_calls += 'v';
    texture_view_components = info->components;
    // No output handle may become owned on a failing allocation.
    *out = reinterpret_cast<VkImageView>(&texture_image);
    return VK_ERROR_OUT_OF_DEVICE_MEMORY;
}
static void VKAPI_CALL texture_destroy_mock(VkDevice, VkImage, const VkAllocationCallbacks*)
{
    texture_calls += 'd';
}
static void VKAPI_CALL texture_free_mock(VkDevice, VkDeviceMemory, const VkAllocationCallbacks*)
{
    texture_calls += 'f';
}

static void test_texture_errors(IDirect3DDevice9* dev)
{
    reset_test();
    p_vkCreateImage = create_image_mock;
    p_vkGetImageMemoryRequirements = texture_requirements_mock;
    p_vkGetPhysicalDeviceMemoryProperties = memory_properties_mock;
    p_vkAllocateMemory = texture_allocate_mock;
    p_vkBindImageMemory = texture_bind_mock;
    p_vkGetImageSubresourceLayout = texture_layout_mock;
    p_vkMapMemory = texture_map_mock;
    p_vkUnmapMemory = texture_unmap_mock;
    p_vkCreateImageView = texture_view_fail;
    p_vkDestroyImage = texture_destroy_mock;
    p_vkFreeMemory = texture_free_mock;
    D3D9Texture old{};
    IDirect3DTexture9* result = &old;
    const unsigned char pixels[16]{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    assert(D3D9_CreateTexture(dev, 2, 2, D3DFMT_A8R8G8B8, nullptr, &result) == D3DERR_INVALIDCALL);
    assert(result == nullptr && texture_calls.empty());
    assert(D3D9_CreateTexture(dev, UINT32_MAX, UINT32_MAX, D3DFMT_A8R8G8B8,
                              pixels, &result) == D3DERR_INVALIDCALL);
    assert(texture_calls.empty());
    assert(D3D9_CreateTexture(dev, 2, 2, D3DFMT_A8R8G8B8, pixels, &result) == D3DERR_INVALIDCALL);
    assert(result == nullptr && texture_calls == "id");
    coherent_memory = true;
    texture_calls.clear();
    assert(D3D9_CreateTexture(dev, 2, 2, D3DFMT_A8R8G8B8, pixels, &result) == D3DERR_INVALIDCALL);
    assert(result == nullptr && texture_calls == "iabdf");
    valid_pitch = true;
    texture_calls.clear();
    assert(D3D9_CreateTexture(dev, 2, 2, D3DFMT_A8R8G8B8, pixels, &result) == D3DERR_INVALIDCALL);
    assert(result == nullptr && texture_calls == "iabmuvdf");
    assert(memcmp(texture_pixels + 4, pixels, 8) == 0 && memcmp(texture_pixels + 16, pixels + 8, 8) == 0);
    assert(texture_pixels[12] == 0 && texture_pixels[24] == 0);
    assert(texture_view_components.a == VK_COMPONENT_SWIZZLE_IDENTITY);
    texture_calls.clear();
    assert(D3D9_CreateTexture(dev, 2, 2, D3DFMT_X8R8G8B8, pixels, &result) == D3DERR_INVALIDCALL);
    assert(result == nullptr && texture_calls == "iabmuvdf");
    assert(texture_view_components.r == VK_COMPONENT_SWIZZLE_IDENTITY &&
           texture_view_components.g == VK_COMPONENT_SWIZZLE_IDENTITY &&
           texture_view_components.b == VK_COMPONENT_SWIZZLE_IDENTITY &&
           texture_view_components.a == VK_COMPONENT_SWIZZLE_ONE);
    assert(memcmp(texture_pixels + 4, pixels, 8) == 0 && memcmp(texture_pixels + 16, pixels + 8, 8) == 0);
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
    p_vkCmdBindPipeline = bind_pipeline_mock;
    p_vkCreateGraphicsPipelines = create_pipelines_mock;
    p_vkDestroyPipeline = destroy_pipeline_mock;
    p_vkCmdPushConstants = push_mock;
    p_vkCmdBindDescriptorSets = bind_descriptor_mock;
    p_vkCmdSetViewport = viewport_mock;
    p_vkCmdSetScissor = scissor_mock;
    p_vkCmdBindVertexBuffers = buffers_mock;
    p_vkCmdDraw = draw_mock;
    p_vkCmdPipelineBarrier = barrier_mock;

    framebuffers.resize(3);
    int image_keys[3]{};
    for (auto& key : image_keys)
        rendered_by_image.push_back(reinterpret_cast<VkSemaphore>(&key));
    vertex_map = vertex_storage;

    auto* dev = &s_device;
    test_texture_errors(dev);
    presentation_ready = false;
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
    RhwVertex strip[5]{};
    for (unsigned i = 0; i < 5; ++i)
        strip[i].x = float(i + 1);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 4, strip, sizeof(*strip)) == D3DERR_INVALIDCALL);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 2, strip, sizeof(*strip)) == D3DERR_INVALIDCALL);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 3, nullptr, sizeof(*strip)) == D3DERR_INVALIDCALL);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, UINT32_MAX, strip, sizeof(*strip)) == D3DERR_INVALIDCALL);
    assert(calls.empty() && draw_count == 0 && draw_cursor == 0);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 5, strip, sizeof(*strip)) == D3D_OK);
    assert(draw_count == 1 && draw_list[0].count == 9 && draw_cursor == sizeof(RhwVertex) * 9);
    const unsigned order[9]{0, 1, 2, 1, 3, 2, 2, 3, 4};
    for (unsigned i = 0; i < 9; ++i)
        assert(memcmp(vertex_storage + sizeof(RhwVertex) * i, &strip[order[i]], sizeof(RhwVertex)) == 0);
    assert(D3D9_Present(dev) == D3D_OK);

    reset_test();
    const D3D9_RECT clip_a{20, 40, 120, 90};
    const D3D9_RECT clip_b{100, 120, 160, 200};
    const D3D9_RECT empty{1, 1, 1, 30};
    const D3D9_RECT outside{0, 0, int32_t(kWidth) + 1, 30};
    const D3D9_RECT negative{-1, 0, 3, 10};
    assert(D3D9_SetScissorRect(dev, &clip_a) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_SCISSORTESTENABLE, 1) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_SCISSORTESTENABLE, 2) == D3DERR_INVALIDCALL);
    assert(D3D9_SetScissorRect(dev, nullptr) == D3DERR_INVALIDCALL);
    assert(D3D9_SetScissorRect(dev, &empty) == D3DERR_INVALIDCALL);
    assert(D3D9_SetScissorRect(dev, &outside) == D3DERR_INVALIDCALL);
    assert(D3D9_SetScissorRect(dev, &negative) == D3DERR_INVALIDCALL);
    assert(D3D9_Clear(dev, D3DCLEAR_TARGET, 0, 0.0f, 0) == D3DERR_INVALIDCALL);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_SetScissorRect(dev, &clip_b) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_SCISSORTESTENABLE, 0) == D3D_OK);
    assert(D3D9_Clear(dev, D3DCLEAR_TARGET, 0, 0.0f, 0) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_Present(dev) == D3D_OK);
    const VkRect2D expected[] = {kFullScissor, {{20, 40}, {100, 50}}, {{20, 40}, {100, 50}},
                                 {{100, 120}, {60, 80}}, kFullScissor};
    assert(drawn_scissors.size() == 5 && scissor_calls == 4);
    for (unsigned i = 0; i < 5; ++i)
        assert(same_scissor(drawn_scissors[i], expected[i]));

    reset_test();
    const VkGraphicsPipelineCreateInfo base{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    blend_formats_supported = false;
    assert(create_blend_pipelines(base, pipelines) == VK_SUCCESS && actual_variants == 1);
    assert(D3D9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, 1) == D3DERR_INVALIDCALL);
    blend_formats_supported = true;
    fail_pipeline_creation = true;
    assert(create_blend_pipelines(base, pipelines) == VK_ERROR_OUT_OF_HOST_MEMORY);
    assert(destroyed_pipelines == 1 && pipelines[SourceAlpha] == VK_NULL_HANDLE);
    fail_pipeline_creation = false;
    assert(create_blend_pipelines(base, pipelines) == VK_SUCCESS && actual_variants == BlendCount);
    assert(create_blend_pipelines(base, textured_pipelines) == VK_SUCCESS);
    assert(D3D9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, 1) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_SRCBLEND, 99) == D3DERR_INVALIDCALL);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_ONE) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, 0) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tri, sizeof(*tri)) == D3D_OK);
    assert(D3D9_Present(dev) == D3D_OK);
    assert((drawn_pipelines == std::vector<VkPipeline>{pipelines[Replace],
            pipelines[SourceAlpha | DestInverseAlpha], pipelines[DestInverseAlpha], pipelines[Replace]}));

    reset_test();
    // Textures can change after a draw is queued or be unbound before Present.
    int descriptors[2]{};
    int pipeline_key{};
    textured_pipelines[Replace] = reinterpret_cast<VkPipeline>(&pipeline_key);
    D3D9Texture textures[2]{};
    int images[2]{};
    textures[0].image = reinterpret_cast<VkImage>(&images[0]);
    textures[1].image = reinterpret_cast<VkImage>(&images[1]);
    textures[0].set = reinterpret_cast<VkDescriptorSet>(&descriptors[0]);
    textures[1].set = reinterpret_cast<VkDescriptorSet>(&descriptors[1]);
    const RhwTexVertex tex_tri[3]{};
    assert(D3D9_SetFVF(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1) == D3D_OK);
    for (auto& tex : textures) {
        assert(D3D9_SetTexture(dev, 0, &tex) == D3D_OK);
        assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tex_tri, sizeof(*tex_tri)) == D3D_OK);
    }
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tex_tri, sizeof(*tex_tri)) == D3D_OK);
    assert(D3D9_SetTexture(dev, 0, nullptr) == D3D_OK);
    assert(D3D9_Present(dev) == D3D_OK);
    assert((drawn_textures == std::vector<VkDescriptorSet>{textures[0].set, textures[1].set, textures[1].set}));
    assert((transitioned_images == std::vector<VkImage>{textures[0].image, textures[1].image}));
    assert(textures[0].shader_read_ready && textures[1].shader_read_ready);
    assert(D3D9_SetTexture(dev, 0, &textures[0]) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tex_tri, sizeof(*tex_tri)) == D3D_OK);
    assert(D3D9_Present(dev) == D3D_OK && transitioned_images.size() == 2);

    reset_test();
    D3D9Texture failed_texture{};
    failed_texture.image = textures[0].image;
    failed_texture.set = textures[0].set;
    assert(D3D9_SetTexture(dev, 0, &failed_texture) == D3D_OK);
    assert(D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 3, tex_tri, sizeof(*tex_tri)) == D3D_OK);
    submit_result = VK_ERROR_DEVICE_LOST;
    assert(D3D9_Present(dev) == D3DERR_DEVICELOST);
    assert(transitioned_images.size() == 1 && !failed_texture.shader_read_ready);
    assert(D3D9_SetTexture(dev, 0, nullptr) == D3D_OK);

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
