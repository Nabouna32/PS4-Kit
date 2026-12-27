/* SPDX-License-Identifier: MIT */
/* Navigation ordinaire sur DVD-Video synthétique non protégé. */
#include <dvdnav/dvdnav.h>
#include <dvdnav/dvdnav_events.h>
#include <dvdnav/version.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const unsigned char *data;
    size_t size, pos;
    unsigned reads,seeks;
} MemoryInput;

static int mem_seek(void *opaque,uint64_t pos)
{
    MemoryInput *in=(MemoryInput *)opaque;
    if(pos>in->size) return -1;
    in->pos=(size_t)pos; in->seeks++;
    return 0;
}
static int mem_read(void *opaque,void *buffer,int count)
{
    MemoryInput *in=(MemoryInput *)opaque;
    if(count<0) return -1;
    size_t length=(size_t)count;
    if(length>in->size-in->pos) length=in->size-in->pos;
    memcpy(buffer,in->data+in->pos,length);
    in->pos+=length; in->reads++;
    return (int)length;
}
static unsigned char *read_file(const char *path,size_t *size)
{
    FILE *f=fopen(path,"rb");
    long length;
    unsigned char *data=NULL;
    if(!f) return NULL;
    if(fseek(f,0,SEEK_END) || (length=ftell(f))<=0 || length>16*1024*1024L
        || fseek(f,0,SEEK_SET)) goto end;
    data=(unsigned char *)malloc((size_t)length);
    if(!data || fread(data,1,(size_t)length,f)!=(size_t)length) {
        free(data); data=NULL;
    } else *size=(size_t)length;
end:
    if(fclose(f)) { free(data); data=NULL; }
    return data;
}

typedef struct {
    unsigned blocks,nav,vts,cell,wait,stop;
} Evidence;

static int play(dvdnav_t *nav,const unsigned char *payload,size_t length,Evidence *e)
{
    int32_t titles=0,parts=0,title=0,part=0;
    uint8_t block[2048];
    size_t cursor=0;
    if(dvdnav_get_number_of_titles(nav,&titles)!=DVDNAV_STATUS_OK || titles!=1
        || dvdnav_get_number_of_parts(nav,1,&parts)!=DVDNAV_STATUS_OK || parts!=1
        || dvdnav_title_play(nav,1)!=DVDNAV_STATUS_OK) return 1;
    for(unsigned iteration=0;iteration<4096;++iteration) {
        int32_t event=-1,len=0;
        if(dvdnav_get_next_block(nav,block,&event,&len)!=DVDNAV_STATUS_OK) return 1;
        switch(event) {
        case DVDNAV_BLOCK_OK:
        case DVDNAV_NAV_PACKET:
            if(len!=2048 || cursor+2048>length || memcmp(block,payload+cursor,2048)) return 1;
            cursor+=2048;
            if(event==DVDNAV_BLOCK_OK) e->blocks++; else e->nav++;
            break;
        case DVDNAV_CELL_CHANGE:
            e->cell++;
            if(dvdnav_current_title_info(nav,&title,&part)!=DVDNAV_STATUS_OK || title!=1 || part!=1)
                return 1;
            break;
        case DVDNAV_VTS_CHANGE: e->vts++; break;
        case DVDNAV_WAIT:
            e->wait++;
            if(dvdnav_wait_skip(nav)!=DVDNAV_STATUS_OK) return 1;
            break;
        case DVDNAV_STOP:
            e->stop++;
            return !(cursor==length && e->blocks && e->nav && e->vts && e->cell);
        case DVDNAV_NOP:
        case DVDNAV_SPU_STREAM_CHANGE:
        case DVDNAV_AUDIO_STREAM_CHANGE:
        case DVDNAV_HIGHLIGHT:
        case DVDNAV_SPU_CLUT_CHANGE:
        case DVDNAV_HOP_CHANNEL:
            break;
        default:
            fprintf(stderr,"Événement inattendu pour le titre sans menu : %d\n",event);
            return 1;
        }
    }
    return 1;
}

int main(int argc,char **argv)
{
    if(argc!=5 || DVDNAV_VERSION!=70000 || strcmp(dvdnav_version(),"7.0.0")) return 1;
    size_t payload_size=0,image_size=0;
    unsigned char *payload=read_file(argv[4],&payload_size);
    unsigned char *image=NULL;
    dvdnav_t *nav=NULL;
    const char *name=NULL,*serial=NULL;
    MemoryInput input={NULL,0,0,0,0};
    dvdnav_stream_cb callbacks={mem_seek,mem_read,NULL};
    Evidence first={0,0,0,0,0,0}, second={0,0,0,0,0,0};
    int status=1;
    if(!payload || payload_size%2048) goto end;
    if(!strcmp(argv[1],"directory")) {
        if(dvdnav_open(&nav,argv[2])!=DVDNAV_STATUS_OK) goto end;
    } else if(!strcmp(argv[1],"image")) {
        if(dvdnav_open(&nav,argv[3])!=DVDNAV_STATUS_OK) goto end;
    } else if(!strcmp(argv[1],"stream")) {
        image=read_file(argv[3],&image_size);
        if(!image) goto end;
        input.data=image; input.size=image_size;
        if(dvdnav_open_stream(&nav,&input,&callbacks)!=DVDNAV_STATUS_OK) goto end;
    } else goto end;
    if(dvdnav_get_title_string(nav,&name)!=DVDNAV_STATUS_OK || !name
        || dvdnav_get_serial_string(nav,&serial)!=DVDNAV_STATUS_OK || !serial) goto end;
    if(!strcmp(argv[1],"directory")) {
        if(name[0] || serial[0]) goto end;
    } else {
        if(strcmp(name,"PS4KIT_DVD_TEST") || !serial[0]) goto end;
    }
    fprintf(stderr,"Métadonnées volume : %s\n",name[0]?name:"indisponibles (dossier)");
    if(play(nav,payload,payload_size,&first)) goto end;
    if(dvdnav_reset(nav)!=DVDNAV_STATUS_OK || play(nav,payload,payload_size,&second)
        || first.blocks!=second.blocks || first.nav!=second.nav || first.stop!=second.stop)
        goto end;
    if(!strcmp(argv[1],"stream") && (!input.reads || !input.seeks)) goto end;
    status=0;
end:
    if(status && nav) fprintf(stderr,"DVDnav : %s\n",dvdnav_err_to_string(nav));
    if(nav && dvdnav_close(nav)!=DVDNAV_STATUS_OK) status=1;
    free(payload); free(image);
    printf("DVDnav %s %s : data=%u NAV=%u VTS=%u cell=%u wait=%u stop=%u replay=%u/%u/%u callbacks=%u/%u (%s)\n",
           DVDNAV_VERSION_STRING,argv[1],first.blocks,first.nav,first.vts,first.cell,
           first.wait,first.stop,second.blocks,second.nav,second.stop,input.reads,input.seeks,
           status?"ECHEC":"OK");
    return status;
}
