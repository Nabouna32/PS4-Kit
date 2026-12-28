/* SPDX-License-Identifier: MIT */
#include <opus/opusenc.h>
#include <opus/opusfile.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Opusenc ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
enum { FRAME=960, SAMPLES=3840, CAP=65536 };
typedef struct { unsigned char data[CAP]; size_t size; unsigned closes; } Buffer;
static int write_page(void *opaque,const unsigned char *data,opus_int32 count)
{
    Buffer *b=(Buffer *)opaque;
    if(count<0 || (size_t)count>CAP-b->size) return 1;
    memcpy(b->data+b->size,data,(size_t)count);
    b->size+=(size_t)count;
    return 0;
}
static int close_page(void *opaque) { ((Buffer *)opaque)->closes++; return 0; }
static int encode_decode(int pull)
{
    Buffer b; memset(&b,0,sizeof(b));
    OggOpusComments *comments=ope_comments_create();
    CHECK(comments && ope_comments_add(comments,"TITLE","Kit caf\xC3\xA9")==OPE_OK);
    OpusEncCallbacks cb={write_page,close_page};
    int error=0;
    OggOpusEnc *enc=pull?ope_encoder_create_pull(comments,48000,1,0,&error):
                         ope_encoder_create_callbacks(&cb,&b,comments,48000,1,0,&error);
    CHECK(enc && error==OPE_OK);
    CHECK(ope_encoder_ctl(enc,OPE_SET_SERIALNO(1004+pull))==OPE_OK);
    CHECK(ope_encoder_ctl(enc,OPUS_SET_BITRATE(64000))==OPE_OK);
    int serial=0;
    CHECK(ope_encoder_ctl(enc,OPE_GET_SERIALNO(&serial))==OPE_OK && serial==1004+pull);
    for(unsigned base=0;base<SAMPLES;base+=FRAME){
        float source[FRAME]; opus_int16 pcm[FRAME];
        for(unsigned i=0;i<FRAME;++i){
            source[i]=(float)(0.25*sin(2.0*3.141592653589793*440.0*(base+i)/48000.0));
            pcm[i]=(opus_int16)lrintf(source[i]*32767.0f);
        }
        CHECK((pull?ope_encoder_write(enc,pcm,FRAME):ope_encoder_write_float(enc,source,FRAME))==OPE_OK);
        if(pull){
            unsigned char *page=NULL; opus_int32 len=0;
            while(ope_encoder_get_page(enc,&page,&len,0)==1) CHECK(write_page(&b,page,len)==0);
        }
    }
    CHECK(ope_encoder_drain(enc)==OPE_OK);
    if(pull){
        unsigned char *page=NULL; opus_int32 len=0;
        while(ope_encoder_get_page(enc,&page,&len,1)==1) CHECK(write_page(&b,page,len)==0);
    }
    ope_encoder_destroy(enc); ope_comments_destroy(comments);
    CHECK(b.closes==(pull?0u:1u) && b.size>0);
    OggOpusFile *stream=op_open_memory(b.data,b.size,&error);
    CHECK(stream && error==0 && op_seekable(stream) && op_channel_count(stream,-1)==1);
    CHECK(op_serialno(stream,0)==(opus_uint32)(1004+pull) && op_pcm_total(stream,-1)==SAMPLES);
    const OpusTags *tags=op_tags(stream,0); CHECK(tags);
    const char *title=opus_tags_query(tags,"TITLE",0);
    CHECK(title && strcmp(title,"Kit caf\xC3\xA9")==0);
    unsigned total=0; double energy=0; int got;
    float decoded[FRAME];
    while((got=op_read_float(stream,decoded,FRAME,NULL))>0){
        total+=(unsigned)got;
        for(int i=0;i<got;++i) energy+=decoded[i]*decoded[i];
    }
    CHECK(got==0 && total==SAMPLES && energy>1.0 && energy<SAMPLES);
    CHECK(op_pcm_seek(stream,0)==0 && op_read_float(stream,decoded,FRAME,NULL)>0);
    op_free(stream);
    printf("Opusenc %s : %zu octets, %u échantillons, serial=%d, fermeture=%u\n",
           pull?"pull/PCM16":"callbacks/float",b.size,total,serial,b.closes);
    return 0;
}
int main(void)
{
    CHECK(ope_get_version_string()!=NULL);
    CHECK(encode_decode(0)==0 && encode_decode(1)==0);
    return 0;
}
