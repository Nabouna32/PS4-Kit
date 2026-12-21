// SPDX-License-Identifier: MIT
#include <stdint.h>

typedef int32_t (*UsbInit)(void *);
typedef int32_t (*UsbList)(uint32_t *, int32_t *);
typedef int32_t (*UsbTerm)(void);

static int count_devices(FILE *log, UsbInit init, UsbList list, UsbTerm term, int *can_unload)
{
    char line[160];
    if (!init || !list || !term)
        return record(log, "USB268 skip=missing-export\n");
    if (!record(log, "USB268 stage=init\n")) return 0;
    int32_t rc = init(NULL);
    snprintf(line, sizeof line, "USB268 init=%08x\n", (unsigned)rc);
    int ok = record(log, line);
    if (rc) return ok;
    *can_unload = 0;
#ifdef __ORBIS__
    sleep(2);
#endif
    if (ok && (ok = record(log, "USB268 stage=list\n"))) {
        // Le compteur est une sortie dans l’exemple PS4. Ne lire aucun identifiant.
        enum { SLOTS = 256 };
        static uint32_t ids[SLOTS + 1];
        ids[SLOTS] = UINT32_MAX;
        int32_t count = 0;
        rc = list(ids, &count);
        int valid = !rc && count >= 0 && count <= SLOTS && ids[SLOTS] == UINT32_MAX;
        snprintf(line, sizeof line, "USB268 devices=%08x count=%d valid=%d guard=%d\n",
                 (unsigned)rc, valid ? (int)count : -1, valid, ids[SLOTS] == UINT32_MAX);
        ok &= record(log, line);
#ifdef __ORBIS__
        if (ok && valid) ok &= scan(log, "");
#endif
    }
    rc = term();
    *can_unload = rc == 0;
    snprintf(line, sizeof line, "USB268 term=%08x\n", (unsigned)rc);
    return record(log, line) && ok;
}
