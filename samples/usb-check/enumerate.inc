// SPDX-License-Identifier: MIT
#include <stdint.h>
#include "directory.inc"
#include "info.inc"

typedef int32_t (*UsbInit)(void *);
typedef int32_t (*UsbList)(uint32_t *, int32_t *);
typedef int32_t (*UsbTerm)(void);

static int count_devices(FILE *log, UsbInit init, UsbList list, UsbTerm term,
                         UsbGetInfo get_info, int (*select_ops)(FILE *, DirectoryOps *),
                         int *can_unload)
{
    char line[160];
    if (!init || !list || !term)
        return record(log, "USB284 skip=missing-export\n");
    if (!record(log, "USB284 stage=init\n")) return 0;
    int32_t rc = init(NULL);
    snprintf(line, sizeof line, "USB284 init=%08x\n", (unsigned)rc);
    int ok = record(log, line);
    if (rc) return ok;
    *can_unload = 0;
    // Inverser la deuxième paire pour distinguer l’ordre et la capacité.
    const int inputs[] = {0, 8, 8, 0, 0, 8};
    enum { SLOTS = 256 };
    static uint32_t ids[SLOTS + 1];
    int intact = 1;
    for (unsigned i = 0; ok && intact && i < sizeof inputs / sizeof *inputs; ++i) {
        if (i == 2 || i == 4) {
            unsigned delay = i == 2 ? 2 : 4;
            if (sleep(delay)) {
                ok = record(log, "USB284 interrupted=1\n");
                break;
            }
        }
        snprintf(line, sizeof line, "USB284 stage=list step=%u input=%d\n", i, inputs[i]);
        if (!(ok = record(log, line))) break;
        for (int j = 0; j <= SLOTS; ++j) ids[j] = UINT32_MAX;
        int32_t count = inputs[i];
        rc = list(ids, &count);
        intact = ids[SLOTS] == UINT32_MAX;
        int in_range = count >= 0 && count <= SLOTS;
        int filled = 0;
        if (!rc && intact && in_range) {
            for (int j = 0; j < count; ++j)
                if (ids[j] != UINT32_MAX) ++filled;
        }
        int valid = !rc && intact && in_range && filled == count &&
                    (!inputs[i] || count <= inputs[i]);
        snprintf(line, sizeof line,
                 "USB284 step=%u input=%d devices=%08x count=%d filled=%d valid=%d guard=%d\n",
                 i, inputs[i], (unsigned)rc, rc ? -1 : (int)count, filled, valid, intact);
        ok = record(log, line);
        if (!rc && !in_range) intact = 0;
        if (ok && intact && i + 1 == sizeof inputs / sizeof *inputs) {
            DirectoryOps ops = {0};
            if (select_ops) ok = select_ops(log, &ops);
            if (ok && valid) ok = describe(log, get_info, ids, count, &ops);
        }
    }
#ifdef __ORBIS__
    if (ok && intact) ok &= scan(log, "");
#endif
    rc = term();
    *can_unload = rc == 0;
    snprintf(line, sizeof line, "USB284 term=%08x\n", (unsigned)rc);
    return record(log, line) && ok;
}
