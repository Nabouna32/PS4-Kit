// SPDX-License-Identifier: MIT
// Seuls les deux premiers compteurs concordants sont interprétés.
typedef struct {
    uint64_t total, available;
    unsigned char reserved[4096 - 16];
} UsbInfo;
typedef int32_t (*UsbGetInfo)(uint32_t, UsbInfo *);

static int describe(FILE *log, UsbGetInfo get_info, const uint32_t *ids, int count, const DirectoryOps *ops)
{
    char line[192];
    if (!get_info) return record(log, "USB284 skip=missing-info\n");
    if (count < 1 || count > 8) return record(log, "USB284 skip=no-usable-list\n");
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < i; ++j)
            if (ids[i] == ids[j]) return record(log, "USB284 skip=duplicate-id\n");
    }
    Summary roots[8] = {0};
    unsigned candidates = 0;
    int target = -1;
    for (int i = 0; i < count; ++i) {
        // Indice local à cette liste, sans supposer de correspondance avec usbN.
        snprintf(line, sizeof line, "USB284 stage=info index=%d\n", i);
        if (!record(log, line)) return 0;
        struct {
            UsbInfo value;
            uint64_t guard;
        } data = {0};
        data.guard = UINT64_MAX;
        int32_t rc = get_info(ids[i], &data.value);
        int intact = data.guard == UINT64_MAX;
        uint64_t total = data.value.total, available = data.value.available;
        volatile unsigned char *raw = (volatile unsigned char *)&data.value;
        for (size_t j = 0; j < sizeof data.value; ++j) raw[j] = 0;
        int valid = !rc && intact && total && available <= total;
        snprintf(line, sizeof line,
                 "USB284 info=%08x index=%d valid=%d guard=%d totalMiB=%llu availableMiB=%llu\n",
                 (unsigned)rc, i, valid, intact, valid ? (unsigned long long)(total >> 20) : 0ULL,
                 valid ? (unsigned long long)(available >> 20) : 0ULL);
        if (!record(log, line) || !intact) return 0;
        if (valid && !inspect_root(log, ops, ids[i], i, &roots[i])) return 0;
        if (valid && (total >> 20) == 119358) {
            target = i;
            ++candidates;
        }
    }
    if (count != 2 || candidates != 1 || roots[target].videos != 1)
        return record(log, "USB284 skip=not-video-target\n");
#ifdef __ORBIS__
    return map_video(log, ids[target], roots[target].video_name);
#else
    return 1;
#endif
}
