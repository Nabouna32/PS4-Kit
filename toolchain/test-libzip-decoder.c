/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <zip.h>

int main(int argc, char **argv) {
    assert(argc == 5);
    for (int i = 1; i < argc; ++i) {
        const int valid = (i % 2) != 0;
        int error = 0;
        zip_t *archive = zip_open(argv[i], ZIP_RDONLY | ZIP_CHECKCONS, &error);
        assert(archive != NULL);
        zip_file_t *entry = zip_fopen(archive, "resource.bin", 0);
        assert(entry != NULL);
        unsigned char data[4096];
        zip_int64_t rc = zip_fread(entry, data, sizeof(data));
        if (valid) {
            assert(rc == sizeof(data));
            for (size_t j = 0; j < sizeof(data); ++j)
                assert(data[j] == (unsigned char)(j % 19));
            assert(zip_fread(entry, data, 1) == 0);
        } else {
            assert(rc == -1);
            error = zip_error_code_zip(zip_file_get_error(entry));
            printf("libzip: fenêtre excessive refusée, code %d\n", error);
            assert(error == ZIP_ER_MEMORY);
        }
        zip_fclose(entry);
        zip_discard(archive);
    }
    puts("libzip: deux fenêtres acceptées, deux fenêtres excessives refusées PASS");
    return 0;
}
