/* SPDX-License-Identifier: MIT */
#include <ogg/ogg.h>
#include <opus/opus.h>
#include <opus/opusfile.h>
#include <vorbis/vorbisenc.h>
#include <vorbis/vorbisfile.h>
#include <FLAC/stream_encoder.h>
#include <FLAC/stream_decoder.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Audio Xiph ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
enum { FRAME=960, FRAMES=4, SAMPLES=FRAME*FRAMES, CAP=256*1024 };
typedef struct { unsigned char data[CAP]; size_t size, offset; unsigned decoded, error; } Buffer;
static int append(Buffer *b,const void *data,size_t n)
{
    if(n>CAP-b->size) return 1;
    memcpy(b->data+b->size,data,n); b->size+=n; return 0;
}
static int pages(ogg_stream_state *s,Buffer *b,int force)
{
    ogg_page p;
    while(force ? ogg_stream_flush(s,&p) : ogg_stream_pageout(s,&p))
        if(append(b,p.header,(size_t)p.header_len) || append(b,p.body,(size_t)p.body_len)) return 1;
    return 0;
}
static int packet(ogg_stream_state *s,Buffer *b,unsigned char *data,long n,long bos,long eos,ogg_int64_t granule,ogg_int64_t seq)
{
    ogg_packet p={data,n,bos,eos,granule,seq};
    return ogg_stream_packetin(s,&p) || pages(s,b,1);
}
static double tone(unsigned i)
{
    /* Une fréquence de référence seule, pas de motif musical. */
    return 0.25*sin(2.0*3.141592653589793*440.0*i/48000.0);
}
static int opus_test(void)
{
    Buffer b; memset(&b,0,sizeof(b));
    int err=0,skip=0;
    OpusEncoder *enc=opus_encoder_create(48000,1,OPUS_APPLICATION_AUDIO,&err);
    CHECK(enc && err==OPUS_OK);
    CHECK(opus_encoder_ctl(enc,OPUS_SET_BITRATE(64000))==OPUS_OK);
    CHECK(opus_encoder_ctl(enc,OPUS_GET_LOOKAHEAD(&skip))==OPUS_OK && skip>0 && skip<FRAME);
    ogg_stream_state os;
    CHECK(ogg_stream_init(&os,1001)==0);
    unsigned char head[19]={'O','p','u','s','H','e','a','d',1,1,0,0,0x80,0xbb,0,0,0,0,0};
    head[10]=(unsigned char)skip; head[11]=(unsigned char)(skip>>8);
    unsigned char tags[19]={'O','p','u','s','T','a','g','s',3,0,0,0,'K','i','t',0,0,0,0};
    CHECK(packet(&os,&b,head,sizeof(head),1,0,0,0)==0);
    CHECK(packet(&os,&b,tags,sizeof(tags),0,0,0,1)==0);
    OpusDecoder *direct=opus_decoder_create(48000,1,&err);
    CHECK(direct && err==OPUS_OK);
    float samples[FRAME],decoded[FRAME]; unsigned char encoded[4096];
    double energy=0;
    for(unsigned f=0;f<FRAMES;++f){
        for(unsigned i=0;i<FRAME;++i) samples[i]=(float)tone(f*FRAME+i);
        int n=opus_encode_float(enc,samples,FRAME,encoded,sizeof(encoded));
        CHECK(n>0);
        CHECK(opus_decode_float(direct,encoded,n,decoded,FRAME,0)==FRAME);
        for(unsigned i=0;i<FRAME;++i) energy+=decoded[i]*decoded[i];
        CHECK(packet(&os,&b,encoded,n,0,f+1==FRAMES,(ogg_int64_t)(f+1)*FRAME,(ogg_int64_t)f+2)==0);
    }
    CHECK(energy>1.0 && energy<SAMPLES);
    opus_encoder_destroy(enc); opus_decoder_destroy(direct); ogg_stream_clear(&os);
    OggOpusFile *stream=op_open_memory(b.data,b.size,&err);
    CHECK(stream && err==0 && op_seekable(stream) && op_channel_count(stream,-1)==1);
    CHECK(op_pcm_total(stream,-1)==SAMPLES-skip);
    const OpusTags *metadata=op_tags(stream,0);
    CHECK(metadata && metadata->vendor && strcmp(metadata->vendor,"Kit")==0);
    int got; unsigned total=0; energy=0;
    while((got=op_read_float(stream,decoded,FRAME,NULL))>0){
        total+=(unsigned)got;
        for(int i=0;i<got;++i) energy+=decoded[i]*decoded[i];
    }
    CHECK(got==0 && total==(unsigned)(SAMPLES-skip) && energy>1.0);
    CHECK(op_pcm_seek(stream,0)==0 && op_read_float(stream,decoded,FRAME,NULL)>0);
    op_free(stream);
    printf("Opus/Ogg : %zu octets, %u échantillons, seek exact, lookahead %d\n",b.size,total,skip);
    return 0;
}
