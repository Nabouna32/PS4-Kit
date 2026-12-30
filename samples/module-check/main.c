// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>

typedef uint32_t (*probe_function)(uint32_t);

int main(void)
{
    char line[128];
    const uint32_t input = UINT32_C(0x2468ace0);
    const uint32_t expected = input ^ UINT32_C(0x13579bdf);
    sceKernelDebugOutText(0, "MODULE_PROBE BEGIN packaged-only version=01.01\n");
    int32_t handle = (int32_t)sceKernelLoadStartModule(
        "/app0/sce_module/libKitProbe.prx", 0, NULL, 0, NULL, NULL);
    snprintf(line, sizeof(line), "MODULE_PROBE LOAD rc=%d hex=0x%08x\n", handle, (unsigned)handle);
    sceKernelDebugOutText(0, line);
    if (handle < 0) {
        sceKernelDebugOutText(0, "MODULE_PROBE END FAIL LOAD\n");
        return 1;
    }
    void *address = NULL;
    int32_t resolved = sceKernelDlsym(handle, "ps4kit_module_probe", &address);
    snprintf(line, sizeof(line), "MODULE_PROBE RESOLVE rc=%d\n", resolved);
    sceKernelDebugOutText(0, line);
    int ok = 0;
    if (resolved == 0 && address != NULL) {
        probe_function call = NULL;
        _Static_assert(sizeof(call) == sizeof(address), "Unsupported function-pointer ABI");
        memcpy(&call, &address, sizeof call);
        uint32_t actual = call(input);
        ok = actual == expected;
        snprintf(line, sizeof(line), "MODULE_PROBE CALL result=%08x expected=%08x\n",
                 (unsigned)actual, (unsigned)expected);
        sceKernelDebugOutText(0, line);
    }
    int32_t stop_result = 0;
    int32_t stopped = sceKernelStopUnloadModule((OrbisKernelModule)handle, 0, NULL, 0, NULL, &stop_result);
    snprintf(line, sizeof(line), "MODULE_PROBE UNLOAD rc=%d result=%d\n", stopped, stop_result);
    sceKernelDebugOutText(0, line);
    ok = ok && stopped == 0 && stop_result == 0;
    sceKernelDebugOutText(0, ok ? "MODULE_PROBE END PASS\n" : "MODULE_PROBE END FAIL\n");
    return ok ? 0 : 1;
}
