/* SPDX-License-Identifier: MIT */
/* Témoin de consommation statique : uniquement mires audio/vidéo synthétiques. */
#ifdef __cplusplus
extern "C" {
#endif
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/pixdesc.h>
#include <libavutil/sha.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
#ifdef __cplusplus
}
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

typedef struct {
    enum AVCodecID codec;
    const char *decoder;
    const char *hash;
    int width, height, format, frames;
    unsigned samples, positive_crossings;
    int16_t previous;
    int peak;
    struct AVSHA *sha;
    struct SwrContext *swr;
} Test;

static int frame(Test *t, const AVFrame *f)
{
    if (t->width) {
        const AVPixFmtDescriptor *d = av_pix_fmt_desc_get((enum AVPixelFormat)f->format);
        if (!d || d->nb_components != 3 || !(d->flags & AV_PIX_FMT_FLAG_PLANAR)
            || f->width != t->width || f->height != t->height || f->format != t->format)
            return -1;
        for (int p = 0; p < 3; p++) {
            const int w = p ? (f->width + (1 << d->log2_chroma_w) - 1) >> d->log2_chroma_w : f->width;
            const int h = p ? (f->height + (1 << d->log2_chroma_h) - 1) >> d->log2_chroma_h : f->height;
            const int stride = w * ((d->comp[p].depth + 7) / 8);
            for (int y = 0; y < h; y++)
                av_sha_update(t->sha, f->data[p] + (ptrdiff_t)y * f->linesize[p], stride);
        }
        t->frames++;
    } else {
        const int cap = 8192;
        int16_t samples[8192];
        uint8_t *dst[] = {(uint8_t *)samples};
        if (f->sample_rate != 48000 || f->ch_layout.nb_channels != 1 || f->nb_samples > cap)
            return -1;
        if (!t->swr) {
            AVChannelLayout mono = AV_CHANNEL_LAYOUT_MONO;
            AVChannelLayout input = {AV_CHANNEL_ORDER_UNSPEC};
            if (av_channel_layout_copy(&input, &f->ch_layout) < 0)
                return -1;
            int rc = swr_alloc_set_opts2(&t->swr, &mono, AV_SAMPLE_FMT_S16, 48000,
                                      &input, (enum AVSampleFormat)f->format, 48000, 0, NULL);
            av_channel_layout_uninit(&input);
            if (rc < 0 || swr_init(t->swr) < 0)
                return -1;
        }
        int n = swr_convert(t->swr, dst, cap, (const uint8_t **)f->extended_data, f->nb_samples);
        if (n < 0 || n != f->nb_samples)
            return -1;
        av_sha_update(t->sha, dst[0], n * 2);
        for (int i = 0; i < n; ++i) {
            if (samples[i] > 0 && t->previous <= 0) t->positive_crossings++;
            t->previous = samples[i];
            int a = samples[i] < 0 ? -samples[i] : samples[i];
            if (a > t->peak) t->peak = a;
        }
        t->samples += (unsigned)n;
    }
    return 0;
}

static int drain(AVCodecContext *ctx, Test *t, AVFrame *f, int flush)
{
    for (;;) {
        int rc = avcodec_receive_frame(ctx, f);
        if (rc == AVERROR_EOF) return 0;
        if (rc == AVERROR(EAGAIN)) return flush ? -1 : 0;
        if (rc < 0 || frame(t, f) < 0) return -1;
        av_frame_unref(f);
    }
}

static int decode(const char *file, Test *t)
{
    AVFormatContext *fmt = NULL;
    AVCodecContext *ctx = NULL;
    AVPacket *pkt = NULL;
    AVFrame *f = NULL;
    const AVCodec *decoder = NULL;
    int stream, status = 1, rc;
    uint8_t digest[32];
    char hash[65] = {0};
    t->sha = av_sha_alloc();
    if (!t->sha || av_sha_init(t->sha, 256) < 0) goto end;
    if (avformat_open_input(&fmt, file, NULL, NULL) < 0 || avformat_find_stream_info(fmt, NULL) < 0)
        goto end;
    stream = av_find_best_stream(fmt, t->width ? AVMEDIA_TYPE_VIDEO : AVMEDIA_TYPE_AUDIO,
                                 -1, -1, NULL, 0);
    if (stream < 0 || fmt->streams[stream]->codecpar->codec_id != t->codec) goto end;
    decoder = t->decoder ? avcodec_find_decoder_by_name(t->decoder) : avcodec_find_decoder(t->codec);
    if (!decoder || !(ctx = avcodec_alloc_context3(decoder))) goto end;
    if (avcodec_parameters_to_context(ctx, fmt->streams[stream]->codecpar) < 0) goto end;
    ctx->thread_count = 2;
    if (avcodec_open2(ctx, decoder, NULL) < 0) goto end;
    pkt = av_packet_alloc(); f = av_frame_alloc();
    if (!pkt || !f) goto end;
    while ((rc = av_read_frame(fmt, pkt)) >= 0) {
        if (pkt->stream_index == stream
            && (avcodec_send_packet(ctx, pkt) < 0 || drain(ctx, t, f, 0) < 0)) goto end;
        av_packet_unref(pkt);
    }
    if (rc != AVERROR_EOF || avcodec_send_packet(ctx, NULL) < 0 || drain(ctx, t, f, 1) < 0)
        goto end;
    av_sha_final(t->sha, digest);
    for (int i = 0; i < 32; ++i) snprintf(hash + 2*i, 3, "%02x", digest[i]);
    if (t->width) {
        if (t->frames != 3 || strcmp(hash, t->hash)) goto end;
    } else if (t->hash) {
        if (t->samples != 4800 || strcmp(hash, t->hash)) goto end;
    } else {
        /* AAC : vérifier durée, fréquence et amplitude, pas un arrondi particulier. */
        if (t->samples < 4600 || t->samples > 5200 || t->positive_crossings < 90
            || t->positive_crossings > 110 || t->peak < 2000 || t->peak > 8000) goto end;
    }
    status = 0;
end:
    fprintf(stderr, "%s : %s frames=%d samples=%u crossings=%u peak=%d sha256=%s (%s)\n",
            file, decoder ? decoder->name : "?", t->frames, t->samples, t->positive_crossings,
            t->peak, hash, status ? "ECHEC" : "OK");
    av_frame_free(&f); av_packet_free(&pkt); avcodec_free_context(&ctx);
    avformat_close_input(&fmt); swr_free(&t->swr); av_free(t->sha);
    return status;
}

static int subtitle(const char *file)
{
    AVFormatContext *fmt = NULL;
    AVCodecContext *ctx = NULL;
    AVPacket *pkt = NULL;
    AVSubtitle sub = {0};
    const AVCodec *decoder = avcodec_find_decoder_by_name("subrip");
    int stream, got = 0, status = 1;
    if (!decoder || avformat_open_input(&fmt, file, NULL, NULL) < 0
        || avformat_find_stream_info(fmt, NULL) < 0) goto end;
    stream = av_find_best_stream(fmt, AVMEDIA_TYPE_SUBTITLE, -1, -1, NULL, 0);
    if (stream < 0 || fmt->streams[stream]->codecpar->codec_id != AV_CODEC_ID_SUBRIP
        || !(ctx = avcodec_alloc_context3(decoder))) goto end;
    if (avcodec_parameters_to_context(ctx, fmt->streams[stream]->codecpar) < 0) goto end;
    ctx->pkt_timebase = fmt->streams[stream]->time_base;
    if (avcodec_open2(ctx, decoder, NULL) < 0 || !(pkt = av_packet_alloc())
        || av_read_frame(fmt, pkt) < 0 || pkt->stream_index != stream) goto end;
    if (av_rescale_q(pkt->pts, ctx->pkt_timebase, (AVRational){1,1000}) != 1000
        || av_rescale_q(pkt->duration, ctx->pkt_timebase, (AVRational){1,1000}) != 1500
        || avcodec_decode_subtitle2(ctx, &sub, &got, pkt) < 0 || !got
        || sub.num_rects != 1 || !sub.rects[0]->ass
        || !strstr(sub.rects[0]->ass, "PS4-Kit test")) goto end;
    av_packet_unref(pkt);
    if (av_read_frame(fmt, pkt) != AVERROR_EOF) goto end;
    status = 0;
end:
    fprintf(stderr, "SubRip texte synthétique, PTS 1000 ms, durée 1500 ms : %s\n",
            status ? "ECHEC" : "OK");
    avsubtitle_free(&sub); av_packet_free(&pkt); avcodec_free_context(&ctx);
    avformat_close_input(&fmt);
    return status;
}

static int protocols(void)
{
    const char *name;
    void *state = NULL;
    int file = 0, http = 0, https = 0, tcp = 0;
    while ((name = avio_enum_protocols(&state, 0))) {
        if (!strcmp(name, "file")) file = 1;
        if (!strcmp(name, "http")) http = 1;
        if (!strcmp(name, "https")) https = 1;
        if (!strcmp(name, "tcp")) tcp = 1;
    }
    fprintf(stderr, "Protocoles déclarés file/http/https/tcp : %d/%d/%d/%d (aucune connexion)\n",
            file, http, https, tcp);
    return !(file && http && https && tcp);
}

/* Symboles internes du contrat réseau vérifiés dans ce témoin de fournisseur,
 * sans adresse, bind, écoute ni connexion. Les applications n'en dépendent pas. */
#ifdef __cplusplus
extern "C" {
#endif
int ff_socket(int af, int type, int proto, void *logctx);
int ff_socket_nonblock(int socket, int enable);
#ifdef __cplusplus
}
#endif

static int socket_flags(void)
{
    int fd = ff_socket(AF_INET, SOCK_STREAM, 0, NULL);
    if (fd < 0) return 1;
    int flags = fcntl(fd, F_GETFD, 0);
    int status = 1;
    if (flags < 0 || !(flags & FD_CLOEXEC)) goto end;
    if (ff_socket_nonblock(fd, 1) < 0) goto end;
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || !(flags & O_NONBLOCK)) goto end;
    if (ff_socket_nonblock(fd, 0) < 0) goto end;
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || (flags & O_NONBLOCK)) goto end;
    status = 0;
end:
    if (close(fd) != 0) status = 1;
    fprintf(stderr, "Drapeaux socket non connectée relus : %s\n", status ? "ECHEC" : "OK");
    return status;
}

#ifdef PS4KIT_FFMPEG_RICH
static int rich_encode(const char *name, int audio, enum AVSampleFormat sample_fmt)
{
    const AVCodec *codec=avcodec_find_encoder_by_name(name);
    AVCodecContext *ctx=codec?avcodec_alloc_context3(codec):NULL;
    AVFrame *f=av_frame_alloc();
    AVPacket *pkt=av_packet_alloc();
    int status=1, packets=0, rc;
    if (!ctx || !f || !pkt) goto end;
    ctx->thread_count=1;
    ctx->bit_rate=audio?64000:100000;
    if (audio) {
        ctx->sample_rate=48000;
        ctx->sample_fmt=sample_fmt;
        av_channel_layout_default(&ctx->ch_layout,1);
        ctx->time_base.num=1; ctx->time_base.den=48000;
    } else {
        ctx->width=64; ctx->height=48; ctx->pix_fmt=AV_PIX_FMT_YUV420P;
        ctx->time_base.num=1; ctx->time_base.den=25;
        ctx->framerate.num=25; ctx->framerate.den=1;
        ctx->gop_size=1; ctx->max_b_frames=0;
    }
    if (avcodec_open2(ctx,codec,NULL)<0) goto end;
    if (audio) {
        f->format=ctx->sample_fmt; f->sample_rate=ctx->sample_rate;
        f->nb_samples=ctx->frame_size;
        if (f->nb_samples<=0 || av_channel_layout_copy(&f->ch_layout,&ctx->ch_layout)<0) goto end;
    } else {
        f->format=ctx->pix_fmt; f->width=ctx->width; f->height=ctx->height;
    }
    if (av_frame_get_buffer(f,32)<0) goto end;
    for (int i=0;i<3;++i) {
        if(av_frame_make_writable(f)<0) goto end;
        if (audio) {
            memset(f->data[0],0,(size_t)f->nb_samples*sizeof(float));
            f->pts=(int64_t)i*f->nb_samples;
        } else {
            for(int plane=0;plane<3;++plane)
                for(int y=0;y<(plane?24:48);++y)
                    memset(f->data[plane]+y*f->linesize[plane],32+plane*64+i*16,(size_t)(plane?32:64));
            f->pts=i;
        }
        if(avcodec_send_frame(ctx,f)<0) goto end;
        while((rc=avcodec_receive_packet(ctx,pkt))>=0) {
            if(pkt->size<=0) goto end;
            ++packets; av_packet_unref(pkt);
        }
        if(rc!=AVERROR(EAGAIN)) goto end;
    }
    if(avcodec_send_frame(ctx,NULL)<0) goto end;
    while((rc=avcodec_receive_packet(ctx,pkt))>=0) {
        if(pkt->size<=0) goto end;
        ++packets; av_packet_unref(pkt);
    }
    if(rc!=AVERROR_EOF || packets<=0) goto end;
    printf("FFmpeg rich %s: %d packets\n",name,packets);
    status=0;
end:
    av_packet_free(&pkt); av_frame_free(&f); avcodec_free_context(&ctx);
    return status;
}
static int rich_profile(void)
{
    struct SwrContext *swr=NULL;
    AVChannelLayout mono=AV_CHANNEL_LAYOUT_MONO;
    int16_t input[4410]={0}, output[4832]={0};
    const uint8_t *in[]={(const uint8_t *)input};
    uint8_t *out[]={(uint8_t *)output};
    int status=1, first, last;
    if (!avfilter_get_by_name("ass") || !avfilter_get_by_name("subtitles") ||
        !avcodec_find_decoder_by_name("libdav1d") ||
        avcodec_find_decoder_by_name("libaom-av1")) goto end;
    if (swr_alloc_set_opts2(&swr,&mono,AV_SAMPLE_FMT_S16,48000,&mono,AV_SAMPLE_FMT_S16,44100,0,NULL)<0 ||
        av_opt_set(swr,"resampler","soxr",0)<0 || swr_init(swr)<0) goto end;
    first=swr_convert(swr,out,4832,in,4410);
    if(first<0 || first>4800) goto end;
    out[0]=(uint8_t *)(output+first);
    last=swr_convert(swr,out,4832-first,NULL,0);
    if(last<0 || first+last!=4800) goto end;
    for(int i=0;i<4800;++i) if(output[i]) goto end;
    puts("FFmpeg rich SoXR: 4410->4800 silence exact");
    if(rich_encode("libaom-av1",0,AV_SAMPLE_FMT_NONE) ||
       rich_encode("libvpx",0,AV_SAMPLE_FMT_NONE) ||
       rich_encode("libvpx-vp9",0,AV_SAMPLE_FMT_NONE) ||
       rich_encode("libopus",1,AV_SAMPLE_FMT_FLT) ||
       rich_encode("libvorbis",1,AV_SAMPLE_FMT_FLTP)) goto end;
    status=0;
end:
    swr_free(&swr);
    return status;
}
#endif

int main(int argc, char **argv)
{
    /* Les six archives doivent intervenir dans la liaison. */
    AVFilterGraph *graph = avfilter_graph_alloc();
    struct SwsContext *scale = sws_getContext(64, 48, AV_PIX_FMT_YUV420P, 32, 24,
        AV_PIX_FMT_YUV420P, SWS_BILINEAR, NULL, NULL, NULL);
    if (!graph || !scale) return 1;
    avfilter_graph_free(&graph); sws_freeContext(scale);
#ifdef PS4KIT_FFMPEG_RICH
    if (rich_profile()) return 1;
#endif
    if (argc != 8) return 2;
    if (protocols() || socket_flags() || subtitle(argv[7])) return 1;
    printf("%s\n%s\n", av_version_info(), avcodec_license());
    Test tests[] = {
        {AV_CODEC_ID_H264,NULL,"3ba3474da6551c7dd5e6a6c22140f57c18661c492b43b5090d8796f71ed8bcad",64,48,AV_PIX_FMT_YUV420P},
        {AV_CODEC_ID_VP9,NULL,"d1e8f8d604d69301cd59aa67f40db77ba12633fa561f189a2a32a3ef50b11305",64,48,AV_PIX_FMT_YUV420P},
        {AV_CODEC_ID_PCM_S16LE,NULL,"198afdb284077ade94e767227ead654d4a04acd27fcdd1a0e967703796d53170",0,0,0},
        {AV_CODEC_ID_AAC,NULL,NULL,0,0,0},
        {AV_CODEC_ID_AV1,"libdav1d","86b9d9a3c2e079dc8aba5e7f163dcf2ade0a1293769ceb4778bf5e4c063cb1a9",32,24,AV_PIX_FMT_YUV420P},
        {AV_CODEC_ID_AV1,"libdav1d","5ded9121b7885caa2e13e9d44b1cfdbc566eba5cb6410573cb43b254701ca7bf",32,24,AV_PIX_FMT_YUV420P10LE},
    };
    for (int i = 0; i < 6; i++) if (decode(argv[i+1], &tests[i])) return 1;
    return 0;
}
