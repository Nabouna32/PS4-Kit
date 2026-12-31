// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Readability observation for an ordinary app-selected path. Not lstat:
// open may require permissions and this does not confine parent traversal.
// Callers exclude known special directory entries before calling.
static inline int ps4_kit_readable_entry(const char *path, struct stat *out)
{
    if (!path || path[0] != '/' || !out) return EINVAL;
    size_t length = strlen(path);
    if (length > 1 && path[length - 1] == '/') return EINVAL;
    errno = 0;
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW, 0);
    if (fd < 0) return errno ? errno : EIO;
    struct stat value;
    memset(&value, 0, sizeof(value));
    errno = 0;
    int error = 0;
    if (fstat(fd, &value) != 0) error = errno ? errno : EIO;
    else if (!value.st_mode) error = EIO;
    else if (!S_ISREG(value.st_mode) && !S_ISDIR(value.st_mode)) error = ENOTSUP;
    else if (S_ISREG(value.st_mode) && value.st_size < 0) error = EIO;
    errno = 0;
    if (close(fd) != 0 && !error) error = errno ? errno : EIO;
    if (!error) *out = value;
    return error;
}
