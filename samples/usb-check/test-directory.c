// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int record(FILE *log, const char *s) { return fputs(s, log) >= 0; }
#include "directory.inc"

static unsigned scenario, reads, closes;
static int32_t open_root(uint32_t id, int32_t *fd, uint64_t *size)
{
    assert(id == 42);
    *fd = 0;
    *size = scenario == 2 ? 65537 : 512;
    return scenario == 1 ? -1 : 0;
}

static size_t append(unsigned char *p, const char *name, unsigned type)
{
    size_t n = strlen(name), length = (n + 16) & ~(size_t)7;
    p[4] = (unsigned char)length;
    p[5] = (unsigned char)(length >> 8);
    p[6] = type;
    p[7] = (unsigned char)n;
    memcpy(p + 8, name, n + 1);
    return length;
}

static int32_t read_root(int32_t fd, void *buffer, uint64_t size, uint64_t *bytes)
{
    assert(fd == 0 && size == 512);
    unsigned char *p = buffer;
    ++reads;
    *bytes = 0;
    if (scenario == 3) return -2;
    if (scenario == 4) { *bytes = size + 1; return 0; }
    if (scenario == 5) p[size] = 0;
    if (scenario == 6) { *bytes = 7; return 0; }
    if (scenario == 7) { *bytes = append(p, ".", 4); return 0; }
    if (scenario == 0 && reads == 1) {
        size_t n = append(p, "..", 4);
        n += append(p + n, "PRIVATE_TEST.PKG", 8);
        n += append(p + n, "folder.mp4", 4);
        *bytes = n;
    }
    if (scenario == 0 && reads == 2) *bytes = append(p, "été.MkV", 8);
    return 0;
}

static int32_t close_root(int32_t fd)
{
    assert(!fd);
    ++closes;
    return scenario == 8 ? -3 : 0;
}

#include "file-test.inc"
static int maps, releases;
int32_t sceUsbStorageRequestMap(uint32_t id, const char *path, int32_t lock, uint64_t opts, char *out, uint64_t *features)
{
    assert(!lock && !opts && features);
    ++maps;
    assert(!strcmp(path, "/") || !strcmp(path, "/PRIVATE_TEST"));
    if (id == 4) return (int32_t)0x80f40014;
    if (id == 5) { features[1] = 0; return -1; }
    *features = 0;
    strcpy(out, "/data");
    if (id == 3) out[4096] = 0;
    return id == 1 || id == 3 ? (int32_t)0x80f40014 : 0;
}
int32_t sceUsbStorageRequestUnmap(uint32_t id, const char *path)
{
    assert(id == 2 && !strcmp(path, "/"));
    ++releases;
    return -1;
}

int main(int argc, char **argv)
{
    assert(argc == 2 && !chdir(argv[1]));
    assert(valid_mount("/mnt/usb0", "/") && valid_mount("/usb1/", "/"));
    assert(valid_mount("/usb1/Films", "/Films"));
    assert(!valid_mount("/usb0/other", "/Films") && !valid_mount("/data", "/"));
    assert(!safe_child("..") && !safe_child("a/b") && !safe_child("$RECYCLE.BIN"));
    assert(!safe_child("System Volume Information") && safe_child("Films"));
    Summary sample = {.child = "PRIVATE_TEST"};
    assert(compare_maps(stdout, 1, 0, &sample) && maps == 2 && !releases);
    assert(!compare_maps(stdout, 2, 0, &sample) && maps == 3 && releases == 1);
    assert(!compare_maps(stdout, 3, 0, &sample) && maps == 4 && releases == 1);
    Summary roots[2] = {{.complete = 1, .child = "PRIVATE_TEST"},
                        {.complete = 1, .videos = 1, .child = "PRIVATE_TEST"}};
    uint32_t ids[] = {4, 1};
    assert(compare_devices(stdout, ids, roots) && maps == 8 && releases == 1);
    roots[1].complete = 0;
    assert(compare_devices(stdout, ids, roots) && maps == 8);
    roots[1].complete = 1;
    roots[0].videos = 1;
    assert(compare_devices(stdout, ids, roots) && maps == 8);
    roots[0].videos = 0;
    ids[0] = 5;
    assert(!compare_devices(stdout, ids, roots) && maps == 9 && releases == 1);
    assert(!read_video(stdout, ".", "../clip.mp4"));
    assert(!read_video(stdout, ".", "empty.mp4"));
    assert(!read_video(stdout, ".", "alias.mp4"));
    assert(read_video(stdout, ".", "clip.mp4"));
    DirectoryOps ops = {open_root, read_root, close_root};
    for (scenario = 0; scenario < 10; ++scenario) {
        reads = closes = 0;
        assert(inspect_root(stdout, &ops, 42, 0, NULL) == (scenario != 5 && scenario != 8));
        assert(closes == (scenario != 1));
        assert(reads == (scenario == 0 ? 3 : scenario <= 2 ? 0 : scenario == 7 ? 16 : 1));
    }
    Summary result = {0};
    reads = scenario = 0;
    assert(inspect_root(stdout, &ops, 42, 0, &result));
    assert(result.complete && !strcmp(result.child, "folder.mp4"));
    assert(!strcmp(result.video_name, "été.MkV"));
    ops.close_dir = NULL;
    assert(inspect_root(stdout, &ops, 42, 0, NULL));
    unsigned char p[512] = {0};
    Summary out = {0};
    size_t n = append(p, "x.pkg", 8);
    for (size_t i = 1; i < n; ++i) assert(!parse_entries(p, i, &out));
    p[13] = 1;
    assert(!parse_entries(p, n, &out));
    p[4] = 0;
    assert(!parse_entries(p, n, &out));
    assert(!out.files);
}
