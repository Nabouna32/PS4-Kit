/* SPDX-License-Identifier: MIT */
/* DVD-Video synthétique non protégé : dossier, image et flux mémoire. */
#include <dvdread/dvd_reader.h>
#include <dvdread/ifo_read.h>
#include <dvdread/version.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const unsigned char *data;
    size_t size, pos;
    unsigned reads, seeks;
} MemoryInput;

static int mem_seek(void *opaque, uint64_t pos)
{
    MemoryInput *in = (MemoryInput *)opaque;
    if (pos > in->size) return -1;
    in->pos = (size_t)pos;
    in->seeks++;
    return 0;
}

static int mem_read(void *opaque, void *buffer, int count)
{
    MemoryInput *in = (MemoryInput *)opaque;
    if (count < 0) return -1;
    size_t length = (size_t)count;
    if (length > in->size-in->pos) length=in->size-in->pos;
    memcpy(buffer,in->data+in->pos,length);
    in->pos+=length;
    in->reads++;
    return (int)length;
}

static unsigned char *read_file(const char *path, size_t *size)
{
    FILE *f=fopen(path,"rb");
    long length;
    unsigned char *data=NULL;
    if (!f) return NULL;
    if (fseek(f,0,SEEK_END) || (length=ftell(f)) <= 0 || length>16*1024*1024L
        || fseek(f,0,SEEK_SET)) goto end;
    data=(unsigned char *)malloc((size_t)length);
    if (!data || fread(data,1,(size_t)length,f)!=(size_t)length) {
        free(data); data=NULL;
    } else {
        *size=(size_t)length;
    }
end:
    if (fclose(f)) { free(data); data=NULL; }
    return data;
}

static int info(dvd_reader_t *dvd, int title, const char *tag, ssize_t blocks)
{
    dvd_file_t *file=DVDOpenFile(dvd,title,DVD_READ_INFO_FILE);
    unsigned char signature[12];
    int status=1;
    if (!file) return 1;
    if (DVDFileSize(file)==blocks && DVDReadBytes(file,signature,sizeof(signature))==12
        && !memcmp(signature,tag,sizeof(signature)) && DVDFileSeek(file,0)==0
        && DVDReadBytes(file,signature,sizeof(signature))==12
        && !memcmp(signature,tag,sizeof(signature))) status=0;
    DVDCloseFile(file);
    return status;
}

static int check_disc(dvd_reader_t *dvd, const unsigned char *payload, size_t len,
                      unsigned char disc_id[16])
{
    int status=1;
    ifo_handle_t *vmg=NULL,*vts=NULL;
    dvd_file_t *vob=NULL;
    unsigned char readback[3*DVD_VIDEO_LB_LEN];
    ssize_t blocks=(ssize_t)(len/DVD_VIDEO_LB_LEN);
    if (!dvd || len%DVD_VIDEO_LB_LEN || blocks<3 || DVDDiscID(dvd,disc_id) != 0)
        goto end;
    fprintf(stderr,"DVDDiscID : OK\n");
    vmg=ifoOpen(dvd,0); vts=ifoOpen(dvd,1);
    if (!vmg || !vmg->tt_srpt || vmg->tt_srpt->nr_of_srpts!=1 ||
        !vts || !vts->vtsi_mat || !vts->vts_pgcit || vts->vts_pgcit->nr_of_pgci_srp<1)
        goto end;
    fprintf(stderr,"IFO structurés : OK\n");
    if (info(dvd,0,"DVDVIDEO-VMG",3) || info(dvd,1,"DVDVIDEO-VTS",6)) goto end;
    fprintf(stderr,"IFO signatures : OK\n");
    vob=DVDOpenFile(dvd,1,DVD_READ_TITLE_VOBS);
    if (!vob || DVDFileSize(vob)!=blocks ||
        DVDReadBlocks(vob,0,3,readback)!=3 || memcmp(readback,payload,sizeof(readback)) ||
        DVDReadBlocks(vob,(int)blocks-3,3,readback)!=3
        || memcmp(readback,payload+len-sizeof(readback),sizeof(readback))) goto end;
    status=0;
end:
    if (vob) DVDCloseFile(vob);
    if (vmg) ifoClose(vmg);
    if (vts) ifoClose(vts);
    return status;
}

int main(int argc,char **argv)
{
    if (argc!=5 || DVDREAD_VERSION!=70101) return 1;
    size_t payload_size=0,image_size=0;
    unsigned char *payload=read_file(argv[4],&payload_size);
    unsigned char *image=NULL;
    unsigned char disc_id[16];
    dvd_reader_t *dvd=NULL;
    int status=1;
    MemoryInput input={NULL,0,0,0,0};
    dvd_reader_stream_cb callbacks={mem_seek,mem_read,NULL};
    if (!payload) goto end;
    if (!strcmp(argv[1],"directory")) {
        dvd=DVDOpen(argv[2]);
    } else if (!strcmp(argv[1],"image")) {
        dvd=DVDOpen(argv[3]);
    } else if (!strcmp(argv[1],"stream")) {
        image=read_file(argv[3],&image_size);
        if (!image) goto end;
        input.data=image; input.size=image_size;
        dvd=DVDOpenStream(&input,&callbacks);
    } else goto end;
    fprintf(stderr,"DVDOpen %s : %s\n",argv[1],dvd?"OK":"ECHEC");
    if (check_disc(dvd,payload,payload_size,disc_id)) goto end;
    if (!strcmp(argv[1],"directory")) {
        dvd_reader_t *other=DVDOpenAudio(NULL,NULL,argv[2]);
        if (other) { DVDClose(other); goto end; }
        other=DVDOpenVideoRecording(NULL,NULL,argv[2]);
        if (other) { DVDClose(other); goto end; }
    }

    if (!strcmp(argv[1],"stream") && (!input.reads || !input.seeks)) goto end;
    printf("DiscID : ");
    for (int i=0;i<16;++i) printf("%02x",disc_id[i]);
    puts("");
    status=0;
end:
    if (dvd) DVDClose(dvd);
    free(payload); free(image);
    printf("DVDread %s : %s, blocs VOB=%zu, callbacks %u/%u (%s)\n",
           DVDREAD_VERSION_STRING,argv[1],payload_size/DVD_VIDEO_LB_LEN,input.reads,input.seeks,
           status?"ECHEC":"OK");
    return status;
}
