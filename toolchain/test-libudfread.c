/* SPDX-License-Identifier: MIT */
/* Témoin UDF : image synthétique en lecture seule ou callback mémoire. */
#include <udfread/udfread.h>
#include <udfread/blockinput.h>
#include <udfread/udfread-version.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    udfread_block_input api;
    const unsigned char *data;
    uint32_t blocks;
    unsigned reads, closes;
} MemoryInput;

static uint32_t memory_size(udfread_block_input *api)
{
    return ((MemoryInput *)api)->blocks;
}

static int memory_read(udfread_block_input *api, uint32_t lba, void *buf,
                       uint32_t count, int flags)
{
    MemoryInput *in = (MemoryInput *)api;
    (void)flags;
    if (lba > in->blocks || count > in->blocks - lba) return 0;
    memcpy(buf, in->data + (size_t)lba * UDF_BLOCK_SIZE, (size_t)count * UDF_BLOCK_SIZE);
    in->reads++;
    return (int)count;
}

static int memory_close(udfread_block_input *api)
{
    ((MemoryInput *)api)->closes++;
    return 0;
}

static int expected(const unsigned char *data, size_t offset, size_t length)
{
    for (size_t i = 0; i < length; ++i)
        if (data[i] != (unsigned char)(((offset+i)*37+11)%256)) return 0;
    return 1;
}

static int text_file(udfread *volume, const char *path, const char *text)
{
    UDFFILE *file = udfread_file_open(volume, path);
    if (!file) return 1;
    char data[64];
    size_t size = strlen(text);
    int status = !(udfread_file_size(file) == (int64_t)size
        && udfread_file_read(file, data, sizeof(data)) == (ssize_t)size
        && !memcmp(data, text, size) && udfread_file_read(file, data, sizeof(data)) == 0);
    udfread_file_close(file);
    return status;
}

static int check_volume(udfread *volume)
{
    const char *id = udfread_get_volume_id(volume);
    unsigned char set_id[128];
    UDFDIR *root = NULL, *nested = NULL;
    UDFFILE *payload = NULL, *missing;
    struct udfread_dirent entry;
    unsigned files = 0, directories = 0;
    unsigned char data[3*UDF_BLOCK_SIZE];
    int status = 1;
    if (!id || strcmp(id, "PS4KIT_UDF_TEST")
        || udfread_get_volume_set_id(volume, set_id, sizeof(set_id)) != sizeof(set_id))
        goto end;
    root = udfread_opendir(volume, "/");
    if (!root) goto end;
    while (udfread_readdir(root, &entry)) {
        if (!strcmp(entry.d_name,".") || !strcmp(entry.d_name,"..")) continue;
        if (!strcmp(entry.d_name,"nested") && entry.d_type == UDF_DT_DIR) directories++;
        else if ((!strcmp(entry.d_name,"hello.txt") || !strcmp(entry.d_name,"empty.txt"))
                 && entry.d_type == UDF_DT_REG) files++;
        else goto end;
    }
    if (files != 2 || directories != 1) goto end;
    udfread_rewinddir(root);
    if (!udfread_readdir(root, &entry)) goto end;
    nested = udfread_opendir_at(root, "nested");
    if (!nested) goto end;
    payload = udfread_file_openat(nested, "payload.bin");
    if (!payload || udfread_file_size(payload) != 7003 || udfread_file_tell(payload) != 0)
        goto end;
    if (udfread_file_lba(payload,0) == 0
        || udfread_read_blocks(payload,data,0,3,0) != 3 || !expected(data,0,sizeof(data)))
        goto end;
    if (udfread_file_seek(payload,2043,UDF_SEEK_SET) != 2043
        || udfread_file_read(payload,data,2101) != 2101 || !expected(data,2043,2101)
        || udfread_file_tell(payload) != 4144
        || udfread_file_seek(payload,-19,UDF_SEEK_END) != 6984
        || udfread_file_read(payload,data,sizeof(data)) != 19 || !expected(data,6984,19)
        || udfread_file_tell(payload) != 7003 || udfread_file_read(payload,data,sizeof(data)) != 0)
        goto end;
    if (text_file(volume,"/hello.txt","PS4-Kit UDF synthétique\n")
        || text_file(volume,"/empty.txt","")
        || text_file(volume,"/nested/café.txt","café UDF\n")) goto end;
    missing = udfread_file_open(volume,"/absent.txt");
    if (missing) { udfread_file_close(missing); goto end; }
    status = 0;
end:
    if (payload) udfread_file_close(payload);
    if (nested) udfread_closedir(nested);
    if (root) udfread_closedir(root);
    return status;
}

int main(int argc, char **argv)
{
    int major=0,minor=0,micro=0,status=1;
    udfread_get_version(&major,&minor,&micro);
    if (major != 1 || minor != 2 || micro != 0 || argc != 2) return 1;
    udfread *volume = udfread_init();
    if (!volume) return 1;
    if (udfread_open(volume,argv[1]) || check_volume(volume)) {
        udfread_close(volume); return 1;
    }
    udfread_close(volume);
    FILE *image = fopen(argv[1],"rb");
    if (!image) return 1;
    long length = 0;
    unsigned char *bytes = NULL;
    MemoryInput input = {{memory_close,memory_read,memory_size},NULL,0,0,0};
    volume = NULL;
    if (fseek(image,0,SEEK_END) || (length=ftell(image)) <= 0
        || length % UDF_BLOCK_SIZE || length > 16*1024*1024L
        || fseek(image,0,SEEK_SET)) goto end;
    bytes=(unsigned char *)malloc((size_t)length);
    if (!bytes || fread(bytes,1,(size_t)length,image) != (size_t)length) goto end;
    input.data=bytes;
    input.blocks=(uint32_t)(length/UDF_BLOCK_SIZE);
    volume=udfread_init();
    if (!volume || udfread_open_input(volume,&input.api) || check_volume(volume)) goto end;
    status=0;
end:
    if (volume) udfread_close(volume);
    if (!status && (!input.reads || input.closes != 1)) status=1;
    free(bytes);
    if (fclose(image)) status=1;
    printf("libudfread %d.%d.%d : fichier + mémoire, lecture seule, blocs=%u lectures=%u fermeture=%u (%s)\n",
           major,minor,micro,input.blocks,input.reads,input.closes,status?"ECHEC":"OK");
    return status;
}
