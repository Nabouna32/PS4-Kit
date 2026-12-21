// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <ps4-kit/volumes.h>
#include <assert.h>
#include <string.h>

#ifdef __ORBIS__
int (*volatile probe_volume)(const char *, Ps4KitVolume *) = ps4_kit_volume_probe;
int main(void) { return !probe_volume; }
#else
static int failure;
static uint64_t generation = 2;

static int sample(const char *path, Ps4KitVolume *out)
{
    if (!strcmp(path, "/mnt/usb0")) return ps4_kit_volume_capacity(out, 1, 512, 16, 8);
    if (!strcmp(path, "/mnt/usb1")) return ps4_kit_volume_capacity(out, 3, 512, 16, 0);
    if (!strcmp(path, "/mnt/clé")) {
        if (failure) return failure;
        return ps4_kit_volume_capacity(out, generation, 4096, 1024, 17);
    }
    return ENOENT;
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    Ps4KitVolume volume;
    assert(ps4_kit_volume_probe(argv[1], &volume) == 0);
    assert(volume.total_bytes && volume.total_bytes >= volume.available_bytes);
    uint64_t total = volume.total_bytes;
    assert(ps4_kit_volume_probe("relative", &volume) == EINVAL);
    assert(ps4_kit_volume_capacity(&volume, 3, 2, UINT64_MAX, 0) == EOVERFLOW);
    assert(ps4_kit_volume_capacity(&volume, 3, 2, 1, 2) == EINVAL);
    assert(ps4_kit_volume_capacity(&volume, 3, 0, 1, 1) == EINVAL);
    assert(volume.total_bytes == total);
    const char *paths[] = {"/mnt/usb0", "/mnt/usb1", "/mnt/clé", "/mnt/usb3"};
    Ps4KitMount confirmed[2], scratch[2];
    size_t count = 0;
    assert(!ps4_kit_scan_volumes(1, paths, 4, sample, confirmed, 2, &count));
    assert(count == 2 && confirmed[0].volume.available_bytes < 1);
    assert(confirmed[1].volume.available_bytes == 17 * 4096);
    assert(ps4_kit_scan_volumes(1, paths, 4, sample, scratch, 1, &count) == ENOBUFS && !count);
    failure = EACCES;
    assert(ps4_kit_scan_volumes(1, paths, 4, sample, scratch, 2, &count) == EACCES && !count);
    failure = EIO;
    assert(ps4_kit_scan_volumes(1, paths, 4, sample, scratch, 2, &count) == EIO && !count);
    assert(confirmed[1].volume.device == 2);
    failure = ENOENT;
    assert(!ps4_kit_scan_volumes(1, paths, 4, sample, scratch, 2, &count) && count == 1);
    failure = 0;
    generation = 8;
    assert(!ps4_kit_scan_volumes(1, paths, 4, sample, scratch, 2, &count));
    assert(count == 2 && scratch[1].volume.device == 8);
    return 0;
}
#endif
