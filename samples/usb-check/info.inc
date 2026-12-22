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
    if (!get_info) return record(log, "USB288 skip=missing-info\n");
    if (count < 1 || count > 8) return record(log, "USB288 skip=no-usable-list\n");
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < i; ++j)
            if (ids[i] == ids[j]) return record(log, "USB288 skip=duplicate-id\n");
    }
    Summary roots[8] = {0};
    unsigned candidates = 0;
    int target = -1;
    for (int i = 0; i < count; ++i) {
        // Indice local à cette liste, sans supposer de correspondance avec usbN.
        snprintf(line, sizeof line, "USB288 stage=info index=%d\n", i);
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
                 "USB288 info=%08x index=%d valid=%d guard=%d totalMiB=%llu availableMiB=%llu\n",
                 (unsigned)rc, i, valid, intact, valid ? (unsigned long long)(total >> 20) : 0ULL,
                 valid ? (unsigned long long)(available >> 20) : 0ULL);
        if (!record(log, line) || !intact) return 0;
        if (valid && !inspect_root(log, ops, ids[i], i, &roots[i])) return 0;
        if (roots[i].complete && roots[i].videos == 1) {
            target = i;
            ++candidates;
        }
    }
    if (count != 2 || candidates != 1 || !roots[0].complete || !roots[1].complete ||
        roots[0].videos + roots[1].videos != 1)
        return record(log, "USB288 skip=not-video-target\n");
#ifdef __ORBIS__
    if (!compare_maps(log, ids[target], target, &roots[target])) return 0;
    if (!roots[target].child[0] && roots[1 - target].child[0])
        return compare_maps(log, ids[1 - target], 1 - target, &roots[1 - target]);
    return 1;
#else
    (void)target;
    return 1;
#endif
}
