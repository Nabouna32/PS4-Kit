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

/* Filesystem virtuel indépendant : les cinq fichiers du DVD original sont
 * copiés en mémoire avant ouverture. Aucun callback n'ouvre un fichier hôte. */
#define VROOT "/ps4kit-memory-disc"
#define VVIDEO VROOT "/VIDEO_TS"
typedef struct {
    const char *name;
    unsigned char *data;
    size_t size;
} VirtualFile;
typedef struct {
    VirtualFile files[5];
    unsigned fs_closes, dir_opens, dir_closes, file_opens, file_closes, reads, seeks, stats;
} VirtualInput;
typedef struct {
    VirtualInput *input;
    unsigned index;
    int video;
} VirtualDir;
typedef struct {
    VirtualInput *input;
    const VirtualFile *file;
    size_t pos;
} VirtualHandle;

static int is_root(const char *path) {
    return !strcmp(path,VROOT) || !strcmp(path,VROOT "/");
}
static int is_video(const char *path) {
    return !strcmp(path,VVIDEO) || !strcmp(path,VVIDEO "/");
}
static const VirtualFile *lookup(VirtualInput *input,const char *path) {
    size_t prefix=strlen(VVIDEO "/");
    if (strncmp(path,VVIDEO "/",prefix)!=0) return NULL;
    for (unsigned i=0;i<5;i++)
        if (!strcmp(path+prefix,input->files[i].name)) return &input->files[i];
    return NULL;
}
static void virtual_close(dvd_reader_filesystem_h *fs) {
    VirtualInput *input=(VirtualInput *)fs->internal;
    input->fs_closes++;
}
static int virtual_stat(dvd_reader_filesystem_h *fs,const char *path,dvdstat_t *st) {
    VirtualInput *input=(VirtualInput *)fs->internal;
    input->stats++;
    if (is_root(path) || is_video(path)) {
        st->st_mode=DVD_S_IFDIR; st->size=0; return 0;
    }
    const VirtualFile *file=lookup(input,path);
    if (!file) return -1;
    st->st_mode=DVD_S_IFREG; st->size=file->size; return 0;
}
static void *virtual_dir_open(dvd_reader_filesystem_h *fs,const char *path) {
    VirtualInput *input=(VirtualInput *)fs->internal;
    if (!is_root(path) && !is_video(path)) return NULL;
    VirtualDir *dir=(VirtualDir *)calloc(1,sizeof(*dir));
    if (!dir) return NULL;
    dir->input=input; dir->video=is_video(path); input->dir_opens++;
    return dir;
}
static int virtual_dir_read(void *opaque,dvd_dirent_t *entry) {
    VirtualDir *dir=(VirtualDir *)opaque;
    if (dir->video) {
        if (dir->index>=5) return 1;
        snprintf(entry->d_name,sizeof(entry->d_name),"%s",dir->input->files[dir->index++].name);
    } else {
        if (dir->index++) return 1;
        snprintf(entry->d_name,sizeof(entry->d_name),"VIDEO_TS");
    }
    return 0;
}
static void virtual_dir_close(void *opaque) {
    VirtualDir *dir=(VirtualDir *)opaque;
    dir->input->dir_closes++; free(dir);
}
static void *virtual_file_open(dvd_reader_filesystem_h *fs,const char *path) {
    VirtualInput *input=(VirtualInput *)fs->internal;
    const VirtualFile *file=lookup(input,path);
    if (!file) return NULL;
    VirtualHandle *handle=(VirtualHandle *)calloc(1,sizeof(*handle));
    if (!handle) return NULL;
    handle->input=input; handle->file=file; input->file_opens++;
    return handle;
}
static ssize_t virtual_read(void *opaque,char *buffer,size_t size) {
    VirtualHandle *handle=(VirtualHandle *)opaque;
    if (size>handle->file->size-handle->pos) size=handle->file->size-handle->pos;
    memcpy(buffer,handle->file->data+handle->pos,size);
    handle->pos+=size; handle->input->reads++;
    return (ssize_t)size;
}
static off64_t virtual_seek(void *opaque,off64_t offset,int whence) {
    VirtualHandle *handle=(VirtualHandle *)opaque;
    off64_t base;
    if (whence==SEEK_SET) base=0;
    else if (whence==SEEK_CUR) base=(off64_t)handle->pos;
    else if (whence==SEEK_END) base=(off64_t)handle->file->size;
    else return -1;
    if (offset> (off64_t)handle->file->size-base || offset < -base) return -1;
    handle->pos=(size_t)(base+offset); handle->input->seeks++;
    return (off64_t)handle->pos;
}
static int virtual_file_close(void *opaque) {
    VirtualHandle *handle=(VirtualHandle *)opaque;
    handle->input->file_closes++; free(handle); return 0;
}
static int virtual_load(VirtualInput *input,const char *directory) {
    const char *names[]={"VIDEO_TS.BUP","VIDEO_TS.IFO","VTS_01_0.BUP","VTS_01_0.IFO","VTS_01_1.VOB"};
    char path[4096];
    for (unsigned i=0;i<5;i++) {
        input->files[i].name=names[i];
        int n=snprintf(path,sizeof(path),"%s/VIDEO_TS/%s",directory,names[i]);
        if (n<0 || (size_t)n>=sizeof(path)) return 1;
        input->files[i].data=read_file(path,&input->files[i].size);
        if (!input->files[i].data) return 1;
    }
    return 0;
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

static int seek_replay(dvdnav_t *nav,const unsigned char *payload,size_t length)
{
    uint8_t block[2048];
    unsigned count=0;
    for(unsigned iteration=0;iteration<256 && count<3;iteration++) {
        int32_t event=-1,len=0;
        if(dvdnav_get_next_block(nav,block,&event,&len)!=DVDNAV_STATUS_OK) return 1;
        if(event==DVDNAV_BLOCK_OK || event==DVDNAV_NAV_PACKET) {
            if(len!=2048 || ((size_t)count+1)*2048>length ||
                memcmp(block,payload+(size_t)count*2048,2048)) return 1;
            count++;
        }
    }
    if(count!=3 || dvdnav_sector_search(nav,0,SEEK_SET)!=DVDNAV_STATUS_OK) return 1;
    for(unsigned iteration=0;iteration<256;iteration++) {
        int32_t event=-1,len=0;
        if(dvdnav_get_next_block(nav,block,&event,&len)!=DVDNAV_STATUS_OK) return 1;
        if(event==DVDNAV_NAV_PACKET) {
            if(len!=2048 || memcmp(block,payload,2048)) return 1;
            puts("Filesystem mémoire : recherche secteur 0 et premier NAV exact");
            return 0;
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
    dvdnav_t *nav=NULL,*dup=NULL;
    VirtualInput virtual_input;
    memset(&virtual_input,0,sizeof(virtual_input));
    dvd_reader_filesystem_h fs={&virtual_input,virtual_close,virtual_stat,virtual_dir_open,virtual_dir_read,virtual_dir_close,virtual_file_open,virtual_read,virtual_seek,virtual_file_close};
    int virtual_mode=0,virtual_owned=0;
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
    } else if(!strcmp(argv[1],"filesystem")) {
        virtual_mode=1;
        if(virtual_load(&virtual_input,argv[2])) goto end;
        /* Source virtuelle indisponible : l'appelant conserve le FS. */
        if(dvdnav_open_files(&nav,NULL,NULL,VROOT "/unavailable",&fs)!=DVDNAV_STATUS_ERR
            || nav || virtual_input.fs_closes) goto end;
        if(dvdnav_open_files(&nav,NULL,NULL,VROOT,&fs)!=DVDNAV_STATUS_OK) goto end;
        virtual_owned=1;
        if(dvdnav_title_play(nav,1)!=DVDNAV_STATUS_OK || dvdnav_dup(&dup,nav)!=DVDNAV_STATUS_OK) goto end;
        Evidence copy={0,0,0,0,0,0};
        if(seek_replay(dup,payload,payload_size) ||
            dvdnav_reset(dup)!=DVDNAV_STATUS_OK || play(dup,payload,payload_size,&copy)) goto end;
        if(dvdnav_free_dup(dup)!=DVDNAV_STATUS_OK) goto end;
        dup=NULL;
        if(virtual_input.fs_closes || copy.blocks!=411 || copy.nav!=2) goto end;
    } else goto end;
    if(dvdnav_get_title_string(nav,&name)!=DVDNAV_STATUS_OK || !name
        || dvdnav_get_serial_string(nav,&serial)!=DVDNAV_STATUS_OK || !serial) goto end;
    if(!strcmp(argv[1],"directory") || virtual_mode) {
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
    if(dup && dvdnav_free_dup(dup)!=DVDNAV_STATUS_OK) status=1;
    if(nav && dvdnav_close(nav)!=DVDNAV_STATUS_OK) status=1;
    if(virtual_mode) {
        if(!virtual_owned || virtual_input.fs_closes!=1
            || virtual_input.dir_opens!=virtual_input.dir_closes
            || virtual_input.file_opens!=virtual_input.file_closes
            || !virtual_input.dir_opens || !virtual_input.file_opens
            || !virtual_input.reads || !virtual_input.seeks || !virtual_input.stats) status=1;
        printf("Filesystem mémoire : stat=%u dir=%u/%u file=%u/%u read/seek=%u/%u close=%u\n",
            virtual_input.stats,virtual_input.dir_opens,virtual_input.dir_closes,
            virtual_input.file_opens,virtual_input.file_closes,
            virtual_input.reads,virtual_input.seeks,virtual_input.fs_closes);
        for(unsigned i=0;i<5;i++) free(virtual_input.files[i].data);
    }
    free(payload); free(image);
    printf("DVDnav %s %s : data=%u NAV=%u VTS=%u cell=%u wait=%u stop=%u replay=%u/%u/%u callbacks=%u/%u (%s)\n",
           DVDNAV_VERSION_STRING,argv[1],first.blocks,first.nav,first.vts,first.cell,
           first.wait,first.stop,second.blocks,second.nav,second.stop,input.reads,input.seeks,
           status?"ECHEC":"OK");
    return status;
}
