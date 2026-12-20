// d3d9-test: the sample client of the kit's D3D9-on-Vulkan layer (gpu/ps4_d3d9.h).
// Draws two different textures in a single frame, then unbinds before Present. The fixed
// black-and-white checker witnesses descriptor isolation from the movable cyan/magenta checker.
// Logs: /data/ps4-kit/d3d9-test/boot-trace.log (+ crash.log on crash), stdout -> GoldHEN printf.

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include <orbis/Pad.h>
#include <orbis/UserService.h>

#include "ps4_kit.h"
#include "ps4_kit_diag.h"
#include "ps4_vk_wsi.h"
#include "ps4_d3d9.h"

PS4_DIAG_DATA_DIR("/data/ps4-kit/d3d9-test");

static void trace(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void trace(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char line[512];
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    printf("[d3d9-test] %s\n", line);
    ps4_boot_trace(line);
}

constexpr float kWidth = 1920, kHeight = 1080;

int main()
{
    setvbuf(stdout, NULL, _IONBF, 0);
    trace("d3d9-test starting");

    // --- pad (wisp's proven sequence: init both services before opening) ------------------------
    sceUserServiceInitialize(nullptr);
    const int32_t pad_init = scePadInit();
    int32_t user_id = -1;
    int32_t pad = -1;
    if (sceUserServiceGetInitialUser(&user_id) != 0 || user_id < 0) {
        trace("[E] sceUserServiceGetInitialUser failed (pad init %d)", pad_init);
        user_id = -1;
    }
    if (user_id >= 0) {
        pad = scePadOpen(user_id, 0, 0, nullptr);
        if (pad >= 0) {
            OrbisPadData first{};
            scePadReadState(pad, &first);
            trace("pad: user %d, handle %d, connected %u", user_id, pad, first.connected);
        } else {
            trace("[E] scePadOpen(%d) failed: %d (retrying on the loop)", user_id, pad);
            pad = -1;
        }
    }

    // --- a D3D9 program's startup sequence --------------------------------------------------------
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) {
        trace("[E] Direct3DCreate9 failed");
        return 1;
    }
    D3DPRESENT_PARAMETERS pp{};
    pp.back_buffer_width = (uint32_t)kWidth;
    pp.back_buffer_height = (uint32_t)kHeight;
    pp.back_buffer_format = D3DFMT_X8R8G8B8;
    pp.swap_effect = D3DSWAPEFFECT_DISCARD;
    pp.windowed = 1;
    IDirect3DDevice9* dev = nullptr;
    if (D3D9_CreateDevice(d3d, 0, 0, nullptr, 0, &pp, &dev) != D3D_OK || !dev) {
        trace("[E] CreateDevice failed");
        return 1;
    }
    D3D9_SetRenderState(dev, D3DRS_ZENABLE, 0);

    // A 256x256 checker texture (8 px squares, cyan/magenta), the layer's first resource.
    enum { TW = 256, TH = 256 };
    static uint32_t checker[TW * TH];
    for (uint32_t y = 0; y < TH; y++)
        for (uint32_t x = 0; x < TW; x++) {
            const bool square = ((x / 32) + (y / 32)) & 1;
            const uint8_t edge = (x < 4 || y < 4 || x >= TW - 4 || y >= TH - 4) ? 0 : 255;
            checker[y * TW + x] = square ? (0xff << 24 | 0xffu << 8) | edge    // magenta-ish
                                         : (0xff << 24 | 0xffff00u) | edge;    // cyan-ish
        }
    IDirect3DTexture9* checker_tex = nullptr;
    if (D3D9_CreateTexture(dev, TW, TH, D3DFMT_A8R8G8B8, checker, &checker_tex) != D3D_OK) {
        trace("[E] CreateTexture failed");
        return 1;
    }
    constexpr uint32_t patch_size = 16;
    static uint32_t contrast[patch_size * patch_size];
    for (uint32_t y = 0; y < patch_size; ++y)
        for (uint32_t x = 0; x < patch_size; ++x)
            contrast[y * patch_size + x] = ((x / 8) ^ (y / 8)) ? 0xFFFFFFFFu : 0xFF000000u;
    IDirect3DTexture9* contrast_tex = nullptr;
    if (D3D9_CreateTexture(dev, patch_size, patch_size, D3DFMT_A8R8G8B8, contrast, &contrast_tex) != D3D_OK) {
        trace("[E] CreateTexture failed for the second texture");
        return 1;
    }
    trace("renderer up: two textures, including a fixed black-and-white checker");

    // --- the frame loop: D3D9 calls only -------------------------------------------------
    double hue = 0.0;
    float quad_x = 0.42f * kWidth, quad_y = 0.42f * kHeight;
    bool stick_seen = false;
    bool clip_enabled = false;
    bool square_was_down = false;
    bool alpha_enabled = false;
    bool triangle_was_down = false;
    if (D3D9_SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA) != D3D_OK ||
        D3D9_SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA) != D3D_OK)
        return 1;
    const D3D9_RECT right_half{int32_t(kWidth / 2), 0, int32_t(kWidth), int32_t(kHeight)};
    if (D3D9_SetScissorRect(dev, &right_half) != D3D_OK)
        return 1;
    auto t_start = std::chrono::steady_clock::now();
    for (;;) {
        // pad
        if (pad < 0 && user_id >= 0 && (D3D9_FrameCount() % 120) == 30) {
            pad = scePadOpen(user_id, 0, 0, nullptr);
            if (pad >= 0)
                trace("pad: opened on retry, handle %d", pad);
        }
        if (pad >= 0) {
            OrbisPadData pd{};
            scePadReadState(pad, &pd);
            float lx = (pd.leftStick.x - 128) / 127.0f;
            float ly = (pd.leftStick.y - 128) / 127.0f;
            if (fabsf(lx) < 0.16f) lx = 0.0f;
            if (fabsf(ly) < 0.16f) ly = 0.0f;
            const bool square_down = (pd.buttons & ORBIS_PAD_BUTTON_SQUARE) != 0;
            if (square_down && !square_was_down)
                clip_enabled = !clip_enabled;
            square_was_down = square_down;
            const bool triangle_down = (pd.buttons & ORBIS_PAD_BUTTON_TRIANGLE) != 0;
            if (triangle_down && !triangle_was_down) {
                if (D3D9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, !alpha_enabled) == D3D_OK)
                    alpha_enabled = !alpha_enabled;
                else
                    trace("alpha blending unavailable for this swapchain format");
            }
            triangle_was_down = triangle_down;
            if (pd.buttons & ORBIS_PAD_BUTTON_CROSS) {
                quad_x = 0.42f * kWidth;
                quad_y = 0.42f * kHeight;
            }
            quad_x += lx * 12.0f;
            quad_y += ly * 12.0f;
            quad_x = quad_x < 0.0f ? 0.0f : quad_x > kWidth - 288.0f ? kWidth - 288.0f : quad_x;
            quad_y = quad_y < 0.0f ? 0.0f : quad_y > kHeight - 288.0f ? kHeight - 288.0f : quad_y;
            const bool active = lx != 0.0f || ly != 0.0f;
            if (active && !stick_seen) {
                stick_seen = true;
                trace("pad: left stick active (lx %.2f, ly %.2f)", lx, ly);
            }
        }

        // the frame, the way a D3D9 renderer issues it
        hue += 1.0 / 180.0;
        float c[3];
        for (int i = 0; i < 3; i++)
            c[i] = 0.5f + 0.5f * cosf(6.2831853f * (hue + i / 3.0f));
        const uint32_t bg = 0xff000000u | (uint32_t(c[0] * 255.0f) << 16) | (uint32_t(c[1] * 255.0f) << 8) | uint32_t(c[2] * 255.0f);
        const uint32_t fg = (alpha_enabled ? 0x80000000u : 0xff000000u) | (uint32_t((1.0f - c[0]) * 255.0f) << 16) | (uint32_t((1.0f - c[1]) * 255.0f) << 8) | uint32_t((1.0f - c[2]) * 255.0f);

        D3D9_Clear(dev, D3DCLEAR_TARGET, bg, 1.0f, 0);
        D3D9_BeginScene(dev);
        // one textured quad, 288 px, at the pad-driven position: XYZRHW|DIFFUSE|TEX1 (28 B/vert)
        struct Vert { float x, y, z, rhw; uint32_t color; float u, v; } verts[6] = {
            {quad_x,          quad_y,          0.5f, 1.0f, fg, 0.0f, 0.0f},
            {quad_x + 288.0f, quad_y,          0.5f, 1.0f, fg, 1.0f, 0.0f},
            {quad_x,          quad_y + 288.0f, 0.5f, 1.0f, fg, 0.0f, 1.0f},
            {quad_x + 288.0f, quad_y,          0.5f, 1.0f, fg, 1.0f, 0.0f},
            {quad_x + 288.0f, quad_y + 288.0f, 0.5f, 1.0f, fg, 1.0f, 1.0f},
            {quad_x,          quad_y + 288.0f, 0.5f, 1.0f, fg, 0.0f, 1.0f},
        };
        constexpr float left = 32.f, top = 32.f, edge = 160.f;
        constexpr uint32_t white = 0xFFFFFFFFu;
        const Vert fixed[6] = {
            {left,        top,        0.5f, 1.0f, white, 0.0f, 0.0f},
            {left + edge, top,        0.5f, 1.0f, white, 1.0f, 0.0f},
            {left,        top + edge, 0.5f, 1.0f, white, 0.0f, 1.0f},
            {left + edge, top,        0.5f, 1.0f, white, 1.0f, 0.0f},
            {left + edge, top + edge, 0.5f, 1.0f, white, 1.0f, 1.0f},
            {left,        top + edge, 0.5f, 1.0f, white, 0.0f, 1.0f},
        };
        if (D3D9_SetFVF(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1) != D3D_OK ||
            D3D9_SetRenderState(dev, D3DRS_SCISSORTESTENABLE, clip_enabled) != D3D_OK ||
            D3D9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, alpha_enabled) != D3D_OK ||
            D3D9_SetTexture(dev, 0, checker_tex) != D3D_OK ||
            D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 6, verts, sizeof(Vert)) != D3D_OK ||
            D3D9_SetRenderState(dev, D3DRS_SCISSORTESTENABLE, 0) != D3D_OK ||
            D3D9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, 0) != D3D_OK ||
            D3D9_SetTexture(dev, 0, contrast_tex) != D3D_OK ||
            D3D9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 6, fixed, sizeof(Vert)) != D3D_OK ||
            D3D9_SetTexture(dev, 0, nullptr) != D3D_OK) {
            trace("[E] Could not queue the two-texture witness");
            return 1;
        }
        D3D9_EndScene(dev);
        if (D3D9_Present(dev) != D3D_OK)
            return 1;

        if (D3D9_FrameCount() == 60) {
            ps4kit::FlipInfo fi;
            ps4kit::flip_info(&fi);
            trace("first second done: %llu frame(s) submitted, %lld shown on screen",
                       (unsigned long long)fi.submitted, (long long)fi.shown);
        }
        if (D3D9_FrameCount() % 1800 == 0) {
            ps4kit::PresentStats st = ps4kit::present_stats();
            double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t_start).count();
            trace("up %.0fs: %.1f fps, longest frame %.1f ms, %llu frames total", secs,
                       st.flips_per_second, st.longest_frame_ms, (unsigned long long)D3D9_FrameCount());
        }
    }
    return 0;
}
