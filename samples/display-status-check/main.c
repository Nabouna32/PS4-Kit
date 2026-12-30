// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>

static int dimensions_known(uint32_t width, uint32_t height)
{
    // Ni une limite matérielle, ni une validation de la chaîne HDMI :
    // distinguer simplement les dimensions rapportées d'une valeur absente.
    return width != 0 && height != 0;
}

#ifdef __ORBIS__
#include <stddef.h>
#include <stdarg.h>
#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>

#ifndef BUILD_ID
#error BUILD_ID required
#endif
_Static_assert(sizeof(OrbisVideoOutResolutionStatus) == 48, "Unexpected VideoOut status ABI");
_Static_assert(offsetof(OrbisVideoOutResolutionStatus, refreshRate) == 16,
               "Unexpected refresh field offset");

static void report(const char *fmt, ...)
{
    char line[192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n >= 0 && (size_t)n < sizeof(line))
        sceKernelDebugOutText(0, line);
}

int main(void)
{
    report("DISPLAY BEGIN build=%s\n", BUILD_ID);
    const int32_t handle = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN,
        ORBIS_VIDEO_OUT_BUS_MAIN, 0, NULL);
    report("DISPLAY OPEN rc=%d\n", handle);
    if (handle < 0) {
        report("DISPLAY END FAIL OPEN\n");
        return 1;
    }
    // Port détenu par cette seule application ; pas de configuration de mode,
    // buffer, métadonnée HDR ni modification de protection.
    OrbisVideoOutResolutionStatus info = {0};
    const int32_t result = sceVideoOutGetResolutionStatus(handle, &info);
    report("DISPLAY STATUS rc=%d\n", result);
    int valid = 0;
    if (result == 0) {
        valid = dimensions_known(info.width, info.height);
        report("DISPLAY SIZE width=%u height=%u valid=%d pane=%ux%u pane-valid=%d\n",
               info.width, info.height, valid, info.paneWidth, info.paneHeight,
               dimensions_known(info.paneWidth, info.paneHeight));
        // L'unité et les bits de capacité ne sont pas qualifiés. Valeurs brutes.
        report("DISPLAY RAW refresh=%llu flags=0x%04x\n",
               (unsigned long long)info.refreshRate, (unsigned)info.flags);
    }
    const int32_t close_result = sceVideoOutClose(handle);
    report("DISPLAY CLOSE rc=%d\n", close_result);
    if (result || !valid || close_result) {
        report("DISPLAY END FAIL\n");
        return 1;
    }
    report("DISPLAY END REPORTED_ONLY\n");
    return 0;
}
#else
#include <assert.h>
int main(void)
{
    assert(!dimensions_known(0, 0));
    assert(!dimensions_known(1920, 0));
    assert(!dimensions_known(0, 1080));
    assert(dimensions_known(1280, 720));
    assert(dimensions_known(1920, 1080));
    assert(dimensions_known(3840, 2160));
    puts("DISPLAY host: 6 dimension cases PASS");
    return 0;
}
#endif
