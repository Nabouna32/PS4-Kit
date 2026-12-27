/* SPDX-License-Identifier: MIT */
/* Décodage AV1 synthétique et comparaison des plans visibles. */
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <dav1d/dav1d.h>
#include <dav1d/data.h>
#include <dav1d/picture.h>
#include "test-dav1d-fixtures.h"

#ifdef __cplusplus
extern "C" {
#endif
/* API de test exportée par l'amont, pas une API consommateur publique. */
extern void dav1d_set_cpu_flags_mask(unsigned mask);
#ifdef __cplusplus
}
#endif

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
struct observed {
    unsigned frames,bits;
    size_t bytes;
    uint64_t hash;
    FILE *raw;
};
static int picture(struct observed *o,Dav1dPicture *p)
{
    if(p->p.w!=32 || p->p.h!=24 || (unsigned)p->p.bpc!=o->bits ||
       p->p.layout!=DAV1D_PIXEL_LAYOUT_I420) return -1;
    for(unsigned plane=0;plane<3;++plane) {
        size_t width=plane?16:32,rows=plane?12:24;
        size_t row=width*(o->bits>8?2:1);
        ptrdiff_t stride=p->stride[plane?1:0];
        if(!p->data[plane] || stride<(ptrdiff_t)row) return -1;
        const uint8_t *bytes=(const uint8_t *)p->data[plane];
        for(size_t y=0;y<rows;++y) {
            const uint8_t *r=bytes+y*(size_t)stride;
            if(o->raw && fwrite(r,1,row,o->raw)!=row) return -1;
            for(size_t x=0;x<row;++x) {
                o->hash^=r[x]; o->hash*=UINT64_C(1099511628211);
            }
            o->bytes+=row;
        }
    }
    ++o->frames;
    return 0;
}
static int drain(Dav1dContext *ctx,struct observed *o)
{
    for(unsigned guard=0;guard<8;++guard) {
        Dav1dPicture p;
        memset(&p,0,sizeof(p));
        int rc=dav1d_get_picture(ctx,&p);
        if(rc==DAV1D_ERR(EAGAIN)) return 0;
        if(rc<0) return -1;
        int valid=picture(o,&p);
        dav1d_picture_unref(&p);
        if(valid) return -1;
    }
    return -1;
}
static int decode(const uint8_t *ivf,size_t size,unsigned bits,unsigned mask,
                  uint64_t expected,const char *prefix,unsigned run)
{
    if(size<32 || memcmp(ivf,"DKIF",4) || memcmp(ivf+8,"AV01",4) || le32(ivf+24)!=3) return -1;
    struct observed o;
    memset(&o,0,sizeof(o));
    o.bits=bits; o.hash=UINT64_C(14695981039346656037);
    if(prefix) {
        char path[512];
        int n=snprintf(path,sizeof(path),"%s-%u-%u.yuv",prefix,bits,run);
        if(n<0 || (size_t)n>=sizeof(path)) return -1;
        o.raw=fopen(path,"wb");
        if(!o.raw) return -1;
    }
    Dav1dContext *ctx=NULL;
    Dav1dSettings settings;
    dav1d_default_settings(&settings);
    settings.n_threads=2;
    settings.max_frame_delay=1;
    dav1d_set_cpu_flags_mask(mask);
    int rc=-1;
    if(dav1d_open(&ctx,&settings)<0) goto out;
    {
        size_t pos=32;
        for(unsigned frame=0;frame<3;++frame) {
            if(size-pos<12) goto out;
            uint32_t n=le32(ivf+pos); pos+=12;
            if(!n || n>size-pos) goto out;
            Dav1dData data;
            memset(&data,0,sizeof(data));
            uint8_t *p=dav1d_data_create(&data,n);
            if(!p) goto out;
            memcpy(p,ivf+pos,n); pos+=n;
            unsigned guard=0;
            while(data.sz && guard++<8) {
                int sent=dav1d_send_data(ctx,&data);
                if((sent<0 && sent!=DAV1D_ERR(EAGAIN)) || drain(ctx,&o)) {
                    dav1d_data_unref(&data); goto out;
                }
            }
            int consumed=!data.sz;
            dav1d_data_unref(&data);
            if(!consumed) goto out;
        }
        if(pos!=size || drain(ctx,&o)) goto out;
    }
    if(o.frames==3 && o.bytes==(bits==8?3456u:6912u) && o.hash==expected) rc=0;
out:
    if(ctx) dav1d_close(&ctx);
    if(o.raw && fclose(o.raw)) rc=-1;
    if(rc) fprintf(stderr,"dav1d : bits=%u masque=%u frames=%u bytes=%zu hash=%016" PRIx64 "\n",
                   bits,mask,o.frames,o.bytes,o.hash);
    return rc;
}
int main(int argc,char **argv)
{
    if(strcmp(dav1d_version(),"1.5.5")) return 1;
    /* Masques uniquement restrictifs : C pur, SSE jusqu'à SSE4.1 (Jaguar),
       puis sélection native. Jamais de forçage AVX2 sur un CPU non compatible. */
    const unsigned masks[]={0,7,~0u};
    const char *prefix=argc==2?argv[1]:NULL;
    for(unsigned i=0;i<3;++i) {
        if(decode(av1_ivf8,sizeof(av1_ivf8),8,masks[i],UINT64_C(0x68c3754a85f2c925),prefix,i) ||
           decode(av1_ivf10,sizeof(av1_ivf10),10,masks[i],UINT64_C(0x8600d90b4c81c385),prefix,i)) return 1;
    }
    dav1d_set_cpu_flags_mask(~0u);
    puts("dav1d 1.5.5 : AV1 8/10 bits, 3 images 32x24, C/SSE/native, pixels identiques");
    return 0;
}
