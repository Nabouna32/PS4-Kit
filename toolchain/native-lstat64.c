// SPDX-License-Identifier: MIT
#include <sys/stat.h>

// The OpenOrbis headers normally redirect lstat64 to lstat. Retain the
// weak binary alias for consumers that reference it explicitly.
#undef lstat64
__attribute__((weak)) int lstat64(const char *path, struct stat *out)
{
    return lstat(path, out);
}
