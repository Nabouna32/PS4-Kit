// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Le pont statvfs existant utilise déjà un tampon aligné de 2 344 octets
// et n’interprète que les 72 premiers octets. Aucun nouveau type natif.
enum { BUF_SIZE=2344, PREFIX_SIZE=72, FSID_OFFSET=192 };
typedef union { uint64_t align; unsigned char bytes[BUF_SIZE]; } NativeBuffer;
typedef struct { uint64_t before; NativeBuffer data; uint64_t after; } Guarded;
static const uint64_t before_guard=UINT64_C(0x10c0ffee12345678);
static const uint64_t after_guard=UINT64_C(0x92decafe0badbeef);
_Static_assert(sizeof(NativeBuffer)==BUF_SIZE && offsetof(Guarded,data)==8 &&
               offsetof(Guarded,after)==8+BUF_SIZE,"Buffer contract");

enum { LAYOUT_FREEBSD9=1, LAYOUT_FREEBSD12=2, LAYOUT_OPENORBIS_SCALAR=4 };
typedef struct {
    unsigned mask;
    bool prefix_ok, id_written_equal, id_nonzero;
} Observation;
typedef struct {
    unsigned mask, type_offset, on_offset, name_capacity, id_width;
} Candidate;
static const Candidate candidates[] = {
    {LAYOUT_FREEBSD9, 280, 384, 88, 8},
    {LAYOUT_FREEBSD12,280,1320,1024,8},
    {LAYOUT_OPENORBIS_SCALAR,276,1316,1024,4},
};
_Static_assert(1320+1024==BUF_SIZE && 384+88<=BUF_SIZE && 1316+1024<=BUF_SIZE,
               "Candidate positions must stay inside the existing buffer");

static void set64(unsigned char *p,uint64_t value) {memcpy(p,&value,sizeof(value));}
static uint64_t get64(const unsigned char *p) {uint64_t v;memcpy(&v,p,sizeof(v));return v;}
static int64_t get_signed64(const unsigned char *p) {int64_t v;memcpy(&v,p,sizeof(v));return v;}

static void prepare(Guarded *g,unsigned char tail)
{
    memset(g,0,sizeof(*g));
    g->before=before_guard;
    g->after=after_guard;
    memset(g->data.bytes+PREFIX_SIZE,tail,BUF_SIZE-PREFIX_SIZE);
    // Préfixe de sortie connu du pont statvfs existant.
    set64(g->data.bytes+32,UINT64_MAX);
    set64(g->data.bytes+40,UINT64_MAX);
    set64(g->data.bytes+48,UINT64_C(1)<<63);
}

static bool intact(const Guarded *g)
{return g->before==before_guard && g->after==after_guard;}

static bool prefix(const unsigned char *p)
{
    const uint64_t bsize=get64(p+16), blocks=get64(p+32), free_blocks=get64(p+40);
    const int64_t available=get_signed64(p+48);
    return bsize && blocks && blocks!=UINT64_MAX && free_blocks<=blocks &&
           available!=INT64_MIN && (available<=0 || (uint64_t)available<=blocks);
}

static bool exact_name(const unsigned char *p,unsigned limit,const char *known)
{
    const size_t n=strlen(known);
    return n && n<limit && p[n]==0 && memcmp(p,known,n)==0;
}

static bool consistent_type(const unsigned char *a,const unsigned char *b)
{
    const unsigned char *end_a=memchr(a,0,16), *end_b=memchr(b,0,16);
    return end_a && end_b && end_a!=a && end_b!=b &&
           end_a-a==end_b-b && memcmp(a,b,(size_t)(end_a-a))==0;
}

static Observation classify(const Guarded *a,const Guarded *b,const char *known)
{
    Observation out={0,false,false,false};
    if (!intact(a) || !intact(b) || !known) return out;
    const unsigned char *x=a->data.bytes,*y=b->data.bytes;
    out.prefix_ok=prefix(x) && prefix(y) && get64(x+16)==get64(y+16) &&
                   get64(x+32)==get64(y+32);
    if (!out.prefix_ok) return out;
    unsigned width=0;
    for (size_t i=0;i<sizeof(candidates)/sizeof(candidates[0]);++i) {
        const Candidate *c=&candidates[i];
        if (consistent_type(x+c->type_offset,y+c->type_offset) &&
            exact_name(x+c->on_offset,c->name_capacity,known) &&
            exact_name(y+c->on_offset,c->name_capacity,known)) {
            out.mask|=c->mask;
            width=c->id_width;
        }
    }
    // Ne jamais interpréter l’identifiant si aucune ou plusieurs dispositions correspondent.
    if (!out.mask || (out.mask&(out.mask-1))) return out;
    out.id_written_equal=memcmp(x+FSID_OFFSET,y+FSID_OFFSET,width)==0;
    if (out.id_written_equal) {
        for (unsigned i=0;i<width;++i)
            if (x[FSID_OFFSET+i]!=0) out.id_nonzero=true;
    }
    return out;
}

#ifdef __ORBIS__
#include <errno.h>
#include <fcntl.h>
#include <orbis/libkernel.h>
#include <ps4-kit/volumes.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef BUILD_ID
#error BUILD_ID required
#endif
extern int _fstatfs(int fd, void *out); // contrat du runtime existant

static void report(const char *fmt,...)
{
    char line[256];
    va_list ap;va_start(ap,fmt);
    int n=vsnprintf(line,sizeof(line),fmt,ap);
    va_end(ap);
    if (n>=0 && (size_t)n<sizeof(line)) sceKernelDebugOutText(0,line);
}

static int fd_device(int fd,uint64_t *out)
{
    struct stat identity;
    memset(&identity,0,sizeof(identity));
    identity.st_dev=(dev_t)-1;
    errno=0;
    if (fstat(fd,&identity)!=0) return errno?errno:EIO;
    if (!identity.st_mode || identity.st_dev==(dev_t)-1) return EIO;
    if (!S_ISDIR(identity.st_mode)) return ENOTDIR;
    *out=(uint64_t)identity.st_dev;
    return 0;
}

int main(void)
{
    report("STATFS LAYOUT BEGIN build=%s\n",BUILD_ID);
    uint64_t parent=UINT64_MAX;
    int error=ps4_kit_directory_device("/mnt",&parent);
    if (error || parent==UINT64_MAX) {
        report("STATFS LAYOUT END parent_unavailable error=%d\n",error?error:EIO);
        return 1;
    }
    unsigned observed=0,errors=0;
    for (unsigned slot=0;slot<8;++slot) {
        char path[16];
        snprintf(path,sizeof(path),"/mnt/usb%u",slot);
        errno=0;
        int fd=open(path,O_RDONLY|O_NONBLOCK|O_DIRECTORY|O_NOFOLLOW,0);
        if (fd<0) {
            const int why=errno?errno:EIO;
            report("STATFS SLOT %u %s error=%d\n",slot,why==ENOENT?"ABSENT_PATH":"UNAVAILABLE",why);
            if (why!=ENOENT) ++errors;
            continue;
        }
        uint64_t first=UINT64_MAX,last=UINT64_MAX;
        error=fd_device(fd,&first);
        bool stop=false;
        if (error || first==parent) {
            // Un répertoire sur le même système de fichiers ne prouve pas un montage.
            report("STATFS SLOT %u MOUNT_UNCONFIRMED error=%d\n",slot,error);
            if (error) ++errors;
        } else {
            Guarded a,b;
            prepare(&a,0xa5);prepare(&b,0x5a);
            errno=0;
            const int ra=_fstatfs(fd,a.data.bytes);
            const int ea=ra?(errno?errno:EIO):0;
            int rb=-1,eb=0;
            const bool second_attempted=!ra && intact(&a);
            if (second_attempted) {
                errno=0;
                rb=_fstatfs(fd,b.data.bytes);
                eb=rb?(errno?errno:EIO):0;
            }
            const bool guards=intact(&a)&&intact(&b);
            error=guards?fd_device(fd,&last):EIO;
            const bool same_fd=!error && first==last;
            Observation out={0,false,false,false};
            if (!ra && !rb && guards && same_fd) {
                ++observed;
                out=classify(&a,&b,path);
            } else ++errors;
            // Ne jamais journaliser chemins du noyau, fsid brut, propriétaire ou périphérique.
            report("STATFS SLOT %u rc1=%d err1=%d second=%d rc2=%d err2=%d guards=%d same_fd=%d prefix=%d mask=%u id_written_equal=%d id_nonzero=%d\n",
                   slot,ra,ea,second_attempted,rb,eb,guards,same_fd,out.prefix_ok,out.mask,
                   out.id_written_equal,out.id_nonzero);
            // Une mutation inattendue des gardes interdit de poursuivre les appels.
            if (!guards) stop=true;
        }
        errno=0;
        if (close(fd)!=0) {
            report("STATFS SLOT %u CLOSE_ERROR error=%d\n",slot,errno?errno:EIO);
            ++errors;stop=true;
        }
        if (stop) {
            report("STATFS LAYOUT END STOP observed=%u errors=%u\n",observed,errors);
            return 1;
        }
    }
    report("STATFS LAYOUT END observed=%u errors=%u\n",observed,errors);
    return errors!=0;
}
#else
#include <assert.h>

static void fixture(Guarded *a,Guarded *b)
{
    prepare(a,0xa5);prepare(b,0x5a);
    for (unsigned i=0;i<2;++i) {
        unsigned char *p=i?b->data.bytes:a->data.bytes;
        set64(p+16,4096);set64(p+32,200);set64(p+40,100);set64(p+48,90);
    }
}
static void names(Guarded *a,Guarded *b,const Candidate *c,const char *known)
{
    for (unsigned i=0;i<2;++i) {
        unsigned char *p=i?b->data.bytes:a->data.bytes;
        memcpy(p+c->type_offset,"exfat",6);
        memcpy(p+c->on_offset,known,strlen(known)+1);
    }
}
static void identity(Guarded *a,Guarded *b,unsigned width,unsigned char value)
{
    memset(a->data.bytes+FSID_OFFSET,value,width);
    memset(b->data.bytes+FSID_OFFSET,value,width);
}

int main(void)
{
    Guarded a,b;
    const char *path="/mnt/usb0";
    Observation out;
    for (size_t i=0;i<sizeof(candidates)/sizeof(candidates[0]);++i) {
        fixture(&a,&b);names(&a,&b,&candidates[i],path);
        identity(&a,&b,candidates[i].id_width,0x11);
        out=classify(&a,&b,path);
        assert(out.prefix_ok && out.mask==candidates[i].mask &&
               out.id_written_equal && out.id_nonzero);
    }
    fixture(&a,&b);names(&a,&b,&candidates[1],path);
    out=classify(&a,&b,path);
    assert(out.prefix_ok && out.mask==LAYOUT_FREEBSD12 && !out.id_written_equal && !out.id_nonzero);
    identity(&a,&b,8,0);
    out=classify(&a,&b,path);
    assert(out.id_written_equal && !out.id_nonzero);
    fixture(&a,&b);names(&a,&b,&candidates[0],path);
    names(&a,&b,&candidates[1],path);identity(&a,&b,8,0x22);
    out=classify(&a,&b,path);
    assert(out.mask==(LAYOUT_FREEBSD9|LAYOUT_FREEBSD12) && !out.id_written_equal && !out.id_nonzero);
    fixture(&a,&b);names(&a,&b,&candidates[1],"/mnt/usb1");
    assert(classify(&a,&b,path).mask==0);
    fixture(&a,&b);names(&a,&b,&candidates[1],path);
    memset(a.data.bytes+280,'x',16);memset(b.data.bytes+280,'x',16);
    assert(classify(&a,&b,path).mask==0);
    fixture(&a,&b);names(&a,&b,&candidates[1],path);
    a.data.bytes[1320+strlen(path)]='x';
    assert(classify(&a,&b,path).mask==0);
    fixture(&a,&b);names(&a,&b,&candidates[0],path);
    set64(a.data.bytes+16,0);
    assert(!classify(&a,&b,path).prefix_ok);
    fixture(&a,&b);names(&a,&b,&candidates[2],path);
    b.after^=1;
    assert(!classify(&a,&b,path).prefix_ok);
    fixture(&a,&b);names(&a,&b,&candidates[1],path);
    set64(b.data.bytes+32,201);
    assert(!classify(&a,&b,path).prefix_ok);
    puts("statfs layout host: 12 classification cases PASS");
    return 0;
}
#endif
