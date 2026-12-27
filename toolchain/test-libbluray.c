/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <libbluray/bluray.h>
#include <libbluray/meta_data.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"libbluray ligne %d : %s\n", __LINE__, #x); return 1; } } while (0)
struct stream_input { FILE *file; unsigned reads; };
static int read_blocks(void *opaque, void *buffer, int lba, int blocks)
{
    struct stream_input *input = (struct stream_input *)opaque;
    if (lba < 0 || blocks < 0 || fseeko(input->file, (off_t)lba * 2048, SEEK_SET) != 0) return -1;
    input->reads++;
    return (int)fread(buffer, 2048, (size_t)blocks, input->file);
}
int main(int argc, char **argv)
{
    int major=0, minor=0, micro=0;
    bd_get_version(&major, &minor, &micro);
    CHECK(major == 1 && minor == 5 && micro == 0);
    CHECK(argc == 6);
    BLURAY *bd = bd_init();
    CHECK(bd != NULL);
    struct stream_input input = {NULL, 0};
    if (strcmp(argv[1],"stream") == 0) {
        input.file = fopen(argv[3],"rb");
        CHECK(input.file != NULL && bd_open_stream(bd,&input,read_blocks));
    } else {
        const char *path = strcmp(argv[1],"directory") == 0 ? argv[2] : argv[3];
        CHECK(bd_open_disc(bd,path,NULL));
    }
    const BLURAY_DISC_INFO *disc = bd_get_disc_info(bd);
    CHECK(disc != NULL && disc->bluray_detected && !disc->aacs_detected && !disc->bdplus_detected && !disc->bdj_supported);
    CHECK(bd_get_titles(bd,TITLES_ALL,0) == 1);
    BLURAY_TITLE_INFO *title = bd_get_title_info(bd,0,0);
    CHECK(title != NULL && title->playlist == 0 && title->clip_count == 1 && title->duration > 0 && title->chapter_count >= 1);
    const uint64_t duration = title->duration;
    bd_free_title_info(title);
    title = bd_get_playlist_info(bd,0,0);
    CHECK(title != NULL && title->duration == duration);
    bd_free_title_info(title);
    CHECK(bd_select_playlist(bd,0) && bd_get_title_size(bd) > 1536);
    FILE *ref = fopen(argv[4],"rb");
    CHECK(ref != NULL);
    void *raw = NULL;
    int64_t raw_size = 0;
    CHECK(bd_read_file(bd,"BDMV/STREAM/00000.m2ts",&raw,&raw_size) > 0 && raw != NULL && raw_size > 1536);
    unsigned char expected[1536], actual[1536];
    int64_t offset = 0;
    size_t got;
    while ((got = fread(expected,1,sizeof(expected),ref)) != 0) {
        CHECK(offset + (int64_t)got <= raw_size && memcmp(expected,(unsigned char *)raw + offset,got) == 0);
        offset += (int64_t)got;
    }
    CHECK(offset == raw_size && !ferror(ref) && fclose(ref) == 0);
    free(raw);
    /* La lecture de playlist applique le filtre M2TS des limites de clip.
       Comparer le flux brut via bd_read_file, et le flux de lecture à son rejeu. */
    CHECK(bd_read(bd,expected,sizeof(expected)) == (int)sizeof(expected));
    for (size_t packet = 0; packet < sizeof(expected); packet += 192) CHECK(expected[packet+4] == 0x47);
    CHECK(bd_seek(bd,0) == 0 && bd_tell(bd) == 0);
    CHECK(bd_read(bd,actual,sizeof(actual)) == (int)sizeof(actual));
    CHECK(memcmp(expected,actual,sizeof(actual)) == 0);
    if (strcmp(argv[5],"metadata") == 0) {
        const META_DL *meta = bd_get_meta(bd);
        CHECK(meta != NULL && meta->di_name != NULL && strcmp(meta->di_name,"PS4 Kit synthetic disc") == 0);
        printf("XML : %s\n",meta->di_name);
    }
    bd_close(bd);
    if (input.file) CHECK(input.reads > 0 && fclose(input.file) == 0);
    printf("libbluray 1.5.0 %s: playlist 0, durée %llu, premier bloc et seek/rejeu exacts, callbacks=%u\n",argv[1],(unsigned long long)duration,input.reads);
    return 0;
}
