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

static size_t read_mem(void *dst,size_t size,size_t count,void *opaque)
{
    Buffer *b=(Buffer *)opaque;
    if(!size) return 0;
    size_t items=(b->size-b->offset)/size;
    if(items>count) items=count;
    memcpy(dst,b->data+b->offset,items*size); b->offset+=items*size; return items;
}
static int seek_mem(void *opaque,ogg_int64_t off,int whence)
{
    Buffer *b=(Buffer *)opaque;
    ogg_int64_t origin;
    if(whence==SEEK_SET) origin=0;
    else if(whence==SEEK_CUR) origin=(ogg_int64_t)b->offset;
    else if(whence==SEEK_END) origin=(ogg_int64_t)b->size;
    else return -1;
    if(off < -origin || off > (ogg_int64_t)b->size-origin) return -1;
    b->offset=(size_t)(origin+off); return 0;
}
static long tell_mem(void *opaque) { return (long)((Buffer *)opaque)->offset; }
static int vorbis_test(void)
{
    Buffer b; memset(&b,0,sizeof(b));
    vorbis_info vi; vorbis_info_init(&vi);
    CHECK(vorbis_encode_init_vbr(&vi,1,48000,0.4f)==0);
    vorbis_comment vc; vorbis_comment_init(&vc); vorbis_comment_add_tag(&vc,"ARTIST","Kit test");
    vorbis_dsp_state vd; vorbis_block vb;
    CHECK(vorbis_analysis_init(&vd,&vi)==0 && vorbis_block_init(&vd,&vb)==0);
    ogg_stream_state os; CHECK(ogg_stream_init(&os,1002)==0);
    ogg_packet h,c,k,p;
    CHECK(vorbis_analysis_headerout(&vd,&vc,&h,&c,&k)==0);
    CHECK(ogg_stream_packetin(&os,&h)==0 && ogg_stream_packetin(&os,&c)==0 && ogg_stream_packetin(&os,&k)==0 && pages(&os,&b,1)==0);
    float **samples=vorbis_analysis_buffer(&vd,SAMPLES);
    CHECK(samples);
    for(unsigned i=0;i<SAMPLES;++i) samples[0][i]=(float)tone(i);
    CHECK(vorbis_analysis_wrote(&vd,SAMPLES)==0 && vorbis_analysis_wrote(&vd,0)==0);
    while(vorbis_analysis_blockout(&vd,&vb)==1){
        CHECK(vorbis_analysis(&vb,NULL)==0 && vorbis_bitrate_addblock(&vb)==0);
        while(vorbis_bitrate_flushpacket(&vd,&p)){
            CHECK(ogg_stream_packetin(&os,&p)==0 && pages(&os,&b,0)==0);
        }
    }
    CHECK(pages(&os,&b,1)==0);
    ogg_stream_clear(&os); vorbis_block_clear(&vb); vorbis_dsp_clear(&vd); vorbis_comment_clear(&vc); vorbis_info_clear(&vi);
    OggVorbis_File file;
    ov_callbacks callbacks={read_mem,seek_mem,NULL,tell_mem};
    CHECK(ov_open_callbacks(&b,&file,NULL,0,callbacks)==0);
    CHECK(ov_seekable(&file) && ov_pcm_total(&file,-1)==SAMPLES);
    CHECK(ov_info(&file,-1)->channels==1 && ov_info(&file,-1)->rate==48000);
    const char *artist=vorbis_comment_query(ov_comment(&file,-1),"ARTIST",0);
    CHECK(artist && strcmp(artist,"Kit test")==0);
    long n; unsigned total=0; double energy=0; int section=0;
    while((n=ov_read_float(&file,&samples,FRAME,&section))>0){
        total+=(unsigned)n;
        for(long i=0;i<n;++i) energy+=samples[0][i]*samples[0][i];
    }
    CHECK(n==0 && total==SAMPLES && energy>1.0 && energy<SAMPLES);
    CHECK(ov_pcm_seek(&file,0)==0 && ov_read_float(&file,&samples,FRAME,&section)>0);
    CHECK(ov_clear(&file)==0);
    printf("Vorbis/Ogg : %zu octets, %u échantillons, métadonnée et seek exacts\n",b.size,total);
    return 0;
}

static FLAC__StreamEncoderWriteStatus flac_encoded(const FLAC__StreamEncoder *enc,const FLAC__byte data[],size_t bytes,uint32_t samples,uint32_t frame,void *opaque)
{
    (void)enc; (void)samples; (void)frame;
    return append((Buffer *)opaque,data,bytes) ? FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR : FLAC__STREAM_ENCODER_WRITE_STATUS_OK;
}
static FLAC__StreamDecoderReadStatus flac_read(const FLAC__StreamDecoder *dec,FLAC__byte data[],size_t *bytes,void *opaque)
{
    (void)dec;
    Buffer *b=(Buffer *)opaque;
    if(*bytes>b->size-b->offset) *bytes=b->size-b->offset;
    if(!*bytes) return FLAC__STREAM_DECODER_READ_STATUS_END_OF_STREAM;
    memcpy(data,b->data+b->offset,*bytes); b->offset+=*bytes;
    return FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;
}
static FLAC__int32 pcm(unsigned i) { return (FLAC__int32)((i*101u)%65536u)-32768; }
static FLAC__StreamDecoderWriteStatus flac_decoded(const FLAC__StreamDecoder *dec,const FLAC__Frame *frame,const FLAC__int32 *const channels[],void *opaque)
{
    (void)dec;
    Buffer *b=(Buffer *)opaque;
    if(frame->header.channels!=1 || frame->header.sample_rate!=48000 || frame->header.bits_per_sample!=16 ||
       frame->header.blocksize>SAMPLES-b->decoded) return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
    for(unsigned i=0;i<frame->header.blocksize;++i)
        if(channels[0][i]!=pcm(b->decoded+i)) return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
    b->decoded+=frame->header.blocksize;
    return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}
static void flac_error(const FLAC__StreamDecoder *dec,FLAC__StreamDecoderErrorStatus status,void *opaque)
{
    (void)dec; (void)status; ((Buffer *)opaque)->error++;
}
static int flac_test(int ogg)
{
    Buffer b; memset(&b,0,sizeof(b));
    FLAC__int32 source[SAMPLES];
    for(unsigned i=0;i<SAMPLES;++i) source[i]=pcm(i);
    FLAC__StreamEncoder *enc=FLAC__stream_encoder_new();
    CHECK(enc);
    CHECK(FLAC__stream_encoder_set_channels(enc,1) && FLAC__stream_encoder_set_bits_per_sample(enc,16) &&
          FLAC__stream_encoder_set_sample_rate(enc,48000) && FLAC__stream_encoder_set_compression_level(enc,5) &&
          FLAC__stream_encoder_set_total_samples_estimate(enc,SAMPLES) && FLAC__stream_encoder_set_verify(enc,1));
    if(ogg) CHECK(FLAC__stream_encoder_set_ogg_serial_number(enc,1003));
    FLAC__StreamEncoderInitStatus init=ogg ?
        FLAC__stream_encoder_init_ogg_stream(enc,NULL,flac_encoded,NULL,NULL,NULL,&b) :
        FLAC__stream_encoder_init_stream(enc,flac_encoded,NULL,NULL,NULL,&b);
    CHECK(init==FLAC__STREAM_ENCODER_INIT_STATUS_OK);
    CHECK(FLAC__stream_encoder_process_interleaved(enc,source,SAMPLES) && FLAC__stream_encoder_finish(enc));
    FLAC__stream_encoder_delete(enc);
    FLAC__StreamDecoder *dec=FLAC__stream_decoder_new(); CHECK(dec);
    FLAC__StreamDecoderInitStatus di=ogg ?
        FLAC__stream_decoder_init_ogg_stream(dec,flac_read,NULL,NULL,NULL,NULL,flac_decoded,NULL,flac_error,&b) :
        FLAC__stream_decoder_init_stream(dec,flac_read,NULL,NULL,NULL,NULL,flac_decoded,NULL,flac_error,&b);
    CHECK(di==FLAC__STREAM_DECODER_INIT_STATUS_OK);
    CHECK(FLAC__stream_decoder_process_until_end_of_stream(dec) && b.error==0 && b.decoded==SAMPLES);
    CHECK(FLAC__stream_decoder_finish(dec)); FLAC__stream_decoder_delete(dec);
    printf("%sFLAC : %zu octets, %u échantillons PCM exacts\n",ogg?"Ogg ":"",b.size,b.decoded);
    return 0;
}
int main(void)
{
    CHECK(opus_test()==0);
    CHECK(vorbis_test()==0);
    CHECK(flac_test(0)==0 && flac_test(1)==0);
    return 0;
}
