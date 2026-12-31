// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <ps4-kit/readable_entry.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    char root[] = "/tmp/kit-readable-entry-XXXXXX";
    assert(mkdtemp(root));
    char file[128], link[128], dirlink[128], fifo[128], missing[128], trailing[128];
    assert(snprintf(file, sizeof(file), "%s/file", root) > 0);
    assert(snprintf(link, sizeof(link), "%s/link", root) > 0);
    assert(snprintf(dirlink, sizeof(dirlink), "%s/dirlink", root) > 0);
    assert(snprintf(fifo, sizeof(fifo), "%s/fifo", root) > 0);
    assert(snprintf(missing, sizeof(missing), "%s/missing", root) > 0);
    assert(snprintf(trailing, sizeof(trailing), "%s/dirlink/", root) > 0);
    int fd = open(file, O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(fd >= 0);
    assert(write(fd, "abc", 3) == 3 && close(fd) == 0);
    assert(symlink(file, link) == 0 && symlink(root, dirlink) == 0);
    assert(mkfifo(fifo, 0600) == 0);
    struct stat st, unchanged;
    assert(ps4_kit_readable_entry(file, &st) == 0 && S_ISREG(st.st_mode) && st.st_size == 3);
    assert(ps4_kit_readable_entry(root, &st) == 0 && S_ISDIR(st.st_mode));
    memset(&st, 0xa5, sizeof(st));
    unchanged = st;
    assert(ps4_kit_readable_entry(link, &st) == ELOOP);
    assert(ps4_kit_readable_entry(dirlink, &st) == ELOOP);
    assert(ps4_kit_readable_entry(trailing, &st) == EINVAL);
    assert(ps4_kit_readable_entry(fifo, &st) == ENOTSUP);
    assert(ps4_kit_readable_entry(missing, &st) == ENOENT);
    assert(ps4_kit_readable_entry("relative", &st) == EINVAL);
    assert(ps4_kit_readable_entry(file, NULL) == EINVAL);
    assert(memcmp(&st, &unchanged, sizeof(st)) == 0);
    assert(unlink(file) == 0 && unlink(link) == 0 && unlink(dirlink) == 0 && unlink(fifo) == 0);
    assert(rmdir(root) == 0);
    puts("PASS readable file/directory, no-follow links, nonblocking FIFO rejection, missing/invalid and unchanged output");
}
