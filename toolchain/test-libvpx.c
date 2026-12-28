/* SPDX-License-Identifier: MIT */
#include <vpx/vpx_encoder.h>
#include <vpx/vpx_decoder.h>
#include <vpx/vp8cx.h>
#include <vpx/vp8dx.h>
#include <vpx/vpx_image.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "VPX ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
enum { WIDTH=64, HEIGHT=48, FRAMES=3 };
static unsigned sample(unsigned plane,unsigned x,unsigned y,unsigned frame,unsigned depth)
{
    unsigned v=plane ? 96+plane*16+x/3+y/4+frame : 32+x+y+frame*2;
    return v << (depth-8);
}
static void fill(vpx_image_t *img,unsigned frame,unsigned depth)
{
    for(unsigned plane=0;plane<3;++plane){
        unsigned w=plane?WIDTH/2:WIDTH, h=plane?HEIGHT/2:HEIGHT;
        for(unsigned y=0;y<h;++y){
            unsigned char *line=img->planes[plane]+y*(size_t)img->stride[plane];
            for(unsigned x=0;x<w;++x){
                unsigned v=sample(plane,x,y,frame,depth);
                if(depth>8) ((uint16_t *)line)[x]=(uint16_t)v;
                else line[x]=(uint8_t)v;
            }
        }
    }
}
static int compare_image(const vpx_image_t *img,unsigned frame,unsigned depth,int lossless)
{
    CHECK(img && img->d_w==WIDTH && img->d_h==HEIGHT);
    CHECK(img->bit_depth==depth);
    unsigned maxdiff=0;
    for(unsigned plane=0;plane<3;++plane){
        unsigned w=plane?WIDTH/2:WIDTH, h=plane?HEIGHT/2:HEIGHT;
        for(unsigned y=0;y<h;++y){
            const unsigned char *line=img->planes[plane]+y*(size_t)img->stride[plane];
            for(unsigned x=0;x<w;++x){
                unsigned got=depth>8 ? ((const uint16_t *)line)[x] : line[x];
                unsigned want=sample(plane,x,y,frame,depth);
                unsigned diff=got>want?got-want:want-got;
                if(diff>maxdiff) maxdiff=diff;
            }
        }
    }
    CHECK(maxdiff <= (lossless?0u:12u));
    printf("trame %u, %u bits, écart maximal %u\n",frame,depth,maxdiff);
    return 0;
}
static int test_codec(int vp9,unsigned depth)
{
    vpx_codec_iface_t *encoder=vp9?vpx_codec_vp9_cx():vpx_codec_vp8_cx();
    vpx_codec_iface_t *decoder=vp9?vpx_codec_vp9_dx():vpx_codec_vp8_dx();
    vpx_codec_enc_cfg_t cfg;
    CHECK(vpx_codec_enc_config_default(encoder,&cfg,0)==VPX_CODEC_OK);
    cfg.g_w=WIDTH; cfg.g_h=HEIGHT; cfg.g_threads=2;
    cfg.g_timebase.num=1; cfg.g_timebase.den=30; cfg.g_lag_in_frames=0;
    cfg.rc_end_usage=VPX_Q; cfg.rc_min_quantizer=0; cfg.rc_max_quantizer=vp9?0:8;
    cfg.rc_target_bitrate=3000;
    int high=depth>8;
    if(high){
        cfg.g_profile=2;
        cfg.g_bit_depth=depth==10?VPX_BITS_10:VPX_BITS_12;
        cfg.g_input_bit_depth=depth;
    }
    vpx_codec_ctx_t enc,dec;
    memset(&enc,0,sizeof(enc)); memset(&dec,0,sizeof(dec));
    CHECK(vpx_codec_enc_init(&enc,encoder,&cfg,high?VPX_CODEC_USE_HIGHBITDEPTH:0)==VPX_CODEC_OK);
    if(vp9) CHECK(vpx_codec_control(&enc,VP9E_SET_LOSSLESS,1)==VPX_CODEC_OK);
    CHECK(vpx_codec_control(&enc,VP8E_SET_CPUUSED,4)==VPX_CODEC_OK);
    CHECK(vpx_codec_control(&enc,VP8E_SET_CQ_LEVEL,vp9?0:4)==VPX_CODEC_OK);
    vpx_codec_dec_cfg_t dc; memset(&dc,0,sizeof(dc)); dc.threads=2;
    CHECK(vpx_codec_dec_init(&dec,decoder,&dc,0)==VPX_CODEC_OK);
    vpx_image_t *img=vpx_img_alloc(NULL,high?VPX_IMG_FMT_I42016:VPX_IMG_FMT_I420,WIDTH,HEIGHT,32);
    CHECK(img);
    unsigned frames=0; size_t bytes=0;
    for(unsigned f=0;f<FRAMES;++f){
        fill(img,f,depth);
        vpx_codec_err_t result=vpx_codec_encode(&enc,img,f,1,0,VPX_DL_GOOD_QUALITY);
        if(result!=VPX_CODEC_OK) fprintf(stderr,"encode VP%d : %s ; %s\n",vp9?9:8,
                                      vpx_codec_error(&enc),vpx_codec_error_detail(&enc)?vpx_codec_error_detail(&enc):"");
        CHECK(result==VPX_CODEC_OK);
        vpx_codec_iter_t it=NULL;
        const vpx_codec_cx_pkt_t *pkt;
        while((pkt=vpx_codec_get_cx_data(&enc,&it))!=NULL){
            if(pkt->kind!=VPX_CODEC_CX_FRAME_PKT) continue;
            CHECK(pkt->data.frame.sz>0 && pkt->data.frame.sz<UINT32_MAX);
            bytes+=pkt->data.frame.sz;
            CHECK(vpx_codec_decode(&dec,(const uint8_t *)pkt->data.frame.buf,(unsigned)pkt->data.frame.sz,NULL,0)==VPX_CODEC_OK);
            vpx_codec_iter_t di=NULL; vpx_image_t *out;
            while((out=vpx_codec_get_frame(&dec,&di))!=NULL){
                CHECK(frames<FRAMES && compare_image(out,frames,depth,vp9)==0);
                ++frames;
            }
        }
    }
    CHECK(vpx_codec_encode(&enc,NULL,FRAMES,1,0,VPX_DL_GOOD_QUALITY)==VPX_CODEC_OK);
    CHECK(frames==FRAMES);
    CHECK(vpx_codec_destroy(&enc)==VPX_CODEC_OK && vpx_codec_destroy(&dec)==VPX_CODEC_OK);
    vpx_img_free(img);
    printf("VP%d %u bits : %u trames, %zu octets\n",vp9?9:8,depth,frames,bytes);
    return 0;
}
int main(void)
{
    CHECK(VPX_VERSION_MAJOR(vpx_codec_version())==1 && VPX_VERSION_MINOR(vpx_codec_version())==17);
    CHECK(vpx_codec_build_config() && !strstr(vpx_codec_build_config(),"/tmp/"));
    CHECK(test_codec(0,8)==0);
    CHECK(test_codec(1,8)==0);
    CHECK(test_codec(1,10)==0);
    CHECK(test_codec(1,12)==0);
    return 0;
}
