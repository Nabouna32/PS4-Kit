/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <sys/random.h>
#include <unistd.h>
#include <zip.h>

static int fault;
ssize_t __real_getrandom(void *, size_t, unsigned int);
ssize_t __wrap_getrandom(void *data, size_t count, unsigned int flags) {
    if (fault == 1) {
        errno = EIO;
        return -1;
    }
    if (fault == 2) {
        return count == 0 ? 0 : (ssize_t)count - 1;
    }
    return __real_getrandom(data, count, flags);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    const char *path = argv[1];
    int error = 0;
    for (fault = 1; fault <= 2; ++fault) {
        zip_t *archive = zip_open(path, ZIP_CREATE | ZIP_EXCL, &error);
        assert(archive == NULL && error == ZIP_ER_INTERNAL);
        assert(access(path, F_OK) == -1 && errno == ENOENT);
    }
    for (int test = 1; test <= 2; ++test) {
        fault = 0;
        zip_t *archive = zip_open(path, ZIP_CREATE | ZIP_EXCL, &error);
        assert(archive != NULL);
        static const char content[] = "original synthetic content";
        zip_source_t *source = zip_source_buffer(archive, content, sizeof(content), 0);
        assert(source != NULL && zip_file_add(archive, "content", source, 0) >= 0);
        fault = test;
        assert(zip_close(archive) == -1);
        assert(zip_error_code_zip(zip_get_error(archive)) == ZIP_ER_TMPOPEN);
        assert(zip_error_code_system(zip_get_error(archive)) == EIO);
        zip_discard(archive);
        assert(access(path, F_OK) == -1 && errno == ENOENT);
    }
    puts("libzip: 4 refus de source d'aléa sans création de fichier PASS");
    return 0;
}
