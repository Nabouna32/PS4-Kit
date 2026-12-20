#ifndef PS4_KIT_OVERLAY_STRING_H
#define PS4_KIT_OVERLAY_STRING_H

#include_next <string.h>

/* BSD extension exported by the Orbis libc provider. */
#if defined(_BSD_SOURCE) || defined(_GNU_SOURCE) || (defined(__BSD_VISIBLE) && __BSD_VISIBLE)
#ifdef __cplusplus
extern "C" {
#endif

char *strnstr(const char *haystack, const char *needle, size_t length);

#ifdef __cplusplus
}
#endif
#endif

#endif
