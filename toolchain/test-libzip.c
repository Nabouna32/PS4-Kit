/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zip.h>

static unsigned char first[4096], second[4096];

static void read_entry(const char *path, const unsigned char *expected, zip_uint16_t method) {
    int error = 0;
    zip_t *archive = zip_open(path, ZIP_RDONLY | ZIP_CHECKCONS, &error);
    assert(archive != NULL);
    assert(zip_get_num_entries(archive, 0) == 1);
    zip_stat_t stat;
    zip_stat_init(&stat);
    assert(zip_stat(archive, "resource.bin", ZIP_FL_ENC_UTF_8, &stat) == 0);
    assert(stat.size == sizeof(first) && stat.comp_method == method);
    zip_file_t *entry = zip_fopen(archive, "resource.bin", 0);
    assert(entry != NULL);
    unsigned char result[sizeof(first)];
    assert(zip_fread(entry, result, sizeof(result)) == (zip_int64_t)sizeof(result));
    assert(memcmp(expected, result, sizeof(result)) == 0);
    assert(zip_fread(entry, result, 1) == 0);
    assert(zip_fclose(entry) == 0);
    assert(zip_close(archive) == 0);
}

static void create_entry(const char *path, zip_uint16_t method, zip_uint32_t level,
                         int expect_success) {
    int error = 0;
    zip_t *archive = zip_open(path, ZIP_CREATE | ZIP_EXCL, &error);
    assert(archive != NULL);
    zip_source_t *source = zip_source_buffer(archive, first, sizeof(first), 0);
    assert(source != NULL);
    zip_int64_t item = zip_file_add(archive, "resource.bin", source, ZIP_FL_ENC_UTF_8);
    assert(item >= 0);
    assert(zip_set_file_compression(archive, (zip_uint64_t)item, method, level) == 0);
    int rc = zip_close(archive);
    if (expect_success) {
        assert(rc == 0);
        read_entry(path, first, method);
        assert(remove(path) == 0);
    } else {
        assert(rc == -1);
        assert(zip_error_code_zip(zip_get_error(archive)) == ZIP_ER_MEMORY);
        zip_discard(archive);
        FILE *unexpected = fopen(path, "rb");
        assert(unexpected == NULL);
    }
}

int main(int argc, char **argv) {
    assert(argc == 2);
    const char *path = argv[1];
    assert(strcmp(zip_libzip_version(), "1.12.1") == 0);
    for (size_t i = 0; i < sizeof(first); ++i) {
        first[i] = (unsigned char)(i % 19);
        second[i] = (unsigned char)((i * 3) % 31);
    }
    int error = 0;
    zip_t *archive = zip_open(path, ZIP_CREATE | ZIP_EXCL, &error);
    assert(archive != NULL);
    zip_source_t *source = zip_source_buffer(archive, first, sizeof(first), 0);
    assert(source != NULL);
    zip_int64_t item = zip_file_add(archive, "resource.bin", source, ZIP_FL_ENC_UTF_8);
    assert(item >= 0);
    assert(zip_set_file_compression(archive, (zip_uint64_t)item, ZIP_CM_DEFLATE, 6) == 0);
    assert(zip_close(archive) == 0);
    read_entry(path, first, ZIP_CM_DEFLATE);

    archive = zip_open(path, ZIP_CHECKCONS, &error);
    assert(archive != NULL);
    source = zip_source_buffer(archive, second, sizeof(second), 0);
    assert(source != NULL);
    assert(zip_file_replace(archive, 0, source, 0) == 0);
    zip_discard(archive);
    read_entry(path, first, ZIP_CM_DEFLATE);

    archive = zip_open(path, ZIP_CHECKCONS, &error);
    assert(archive != NULL);
    source = zip_source_buffer(archive, second, sizeof(second), 0);
    assert(source != NULL);
    assert(zip_file_replace(archive, 0, source, 0) == 0);
    assert(zip_set_file_compression(archive, 0, ZIP_CM_STORE, 0) == 0);
    assert(zip_close(archive) == 0);
    read_entry(path, second, ZIP_CM_STORE);
    assert(remove(path) == 0);
    const zip_uint16_t methods[] = {ZIP_CM_BZIP2, ZIP_CM_LZMA, ZIP_CM_XZ, ZIP_CM_ZSTD};
    for (size_t i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i) {
        assert(zip_compression_method_supported(methods[i], 0));
        assert(zip_compression_method_supported(methods[i], 1));
        create_entry(path, methods[i], 3, 1);
    }
    create_entry(path, ZIP_CM_LZMA, 9, 0);
    create_entry(path, ZIP_CM_XZ, 9, 0);
    create_entry(path, ZIP_CM_ZSTD, 22, 0);
    puts("libzip: Store/Deflate/BZip2/LZMA/XZ/Zstd exacts, budgets refusés PASS");
    return 0;
}
