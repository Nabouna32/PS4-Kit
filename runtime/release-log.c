// SPDX-License-Identifier: MIT
#include <errno.h>
#include <stdint.h>

// Politique de liaison du paquet Release. Le runtime commun conserve ses
// retours d’erreur et son éventuel destinataire ps4_boot_trace. Le canal
// de diagnostic noyau est indisponible, sans simuler une écriture réussie.
int32_t __wrap_sceKernelDebugOutText(int32_t channel, const char *format, ...)
{
    (void)channel;
    (void)format;
    return -ENOTSUP;
}
