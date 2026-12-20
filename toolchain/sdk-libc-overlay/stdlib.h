#ifndef PS4_KIT_OVERLAY_STDLIB_H
#define PS4_KIT_OVERLAY_STDLIB_H

#include_next <stdlib.h>

/* BSD extension exported by the Orbis libc provider. */
#if defined(_BSD_SOURCE) || defined(_GNU_SOURCE) || (defined(__BSD_VISIBLE) && __BSD_VISIBLE)
#ifdef __cplusplus
extern "C" {
#endif

const char *getprogname(void);

#ifdef __cplusplus
}
#endif
#endif

#endif
