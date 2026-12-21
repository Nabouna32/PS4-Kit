// SPDX-License-Identifier: MIT
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>

#ifdef __ORBIS__
#define DIR "/data/ps4-kit"
extern int sceKernelDebugOutText(int, const char *);
#else
#define DIR "."
#endif

typedef struct {
    uint64_t size;
    uint64_t bytes;
    void *address;
} ComputeInfo;

_Static_assert(sizeof(ComputeInfo) == 24, "ABI Videodec2");
extern int32_t sceSysmoduleLoadModule(uint32_t);
extern int32_t sceVideodec2QueryComputeMemoryInfo(ComputeInfo *);

static int trace(FILE *file, const char *stage, int32_t rc, uint64_t bytes)
{
    char line[192];
    snprintf(line, sizeof(line), "VD2-156 " BUILD_ID " %lld %s rc=%#x bytes=%llu\n",
             (long long)time(NULL), stage, (unsigned)rc, (unsigned long long)bytes);
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stderr);
#endif
    return file && fputs(line, file) >= 0 && fflush(file) == 0;
}

static int probe(FILE *file)
{
    if (!trace(file, "BEGIN", 0, 0))
        return 0;
    int32_t rc = sceSysmoduleLoadModule(0xcf);
    if (!trace(file, "LOAD", rc, 0) || rc != 0)
        return 0;

    struct {
        ComputeInfo info;
        uint64_t guard[8];
    } result = {{sizeof(ComputeInfo), 0, NULL}, {0}};
    rc = sceVideodec2QueryComputeMemoryInfo(&result.info);
    if (!trace(file, "QUERY", rc, result.info.bytes) || rc != 0)
        return 0;
    for (unsigned i = 0; i < 8; ++i)
        if (result.guard[i] != 0)
            return 0;
    return result.info.size == sizeof(ComputeInfo) && result.info.bytes != 0 &&
           result.info.address == NULL;
}

int main(void)
{
    if (mkdir(DIR, 0777) && errno != EEXIST) {
        trace(NULL, "MKDIR_FAIL", errno, 0);
        return 1;
    }
    FILE *file = fopen(DIR "/vd2-156.log", "a");
    if (!file) {
        trace(NULL, "OPEN_FAIL", errno, 0);
        return 1;
    }
    int ok = probe(file);
    int logged = trace(file, ok ? "END PASS" : "END FAIL", ok ? 0 : -1, 0);
    int closed = fclose(file);
    return !(ok && logged && !closed);
}
