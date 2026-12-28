/* SPDX-License-Identifier: MIT */
#include <lz4.h>
#include <lz4hc.h>
#include <lz4frame.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
int main(void)
{
    REQUIRE(LZ4_versionNumber()==11200 && LZ4_VERSION_NUMBER==11200);
    enum { length=140000, dictlen=4096 };
    char *source=(char*)malloc(length);
    char *output=(char*)malloc(length);
    const int bound=LZ4_compressBound(length);
    char *compressed=(char*)malloc((size_t)bound);
    REQUIRE(source && output && compressed);
    /* Suite originale déterministe et répétitive. */
    for (int i=0;i<length;i++) source[i]=(char)((i*17u+i/41u)%91u+32u);
    int n=LZ4_compress_default(source,compressed,length,bound);
    REQUIRE(n>0 && n<length);
    REQUIRE(LZ4_decompress_safe(compressed,output,n,length)==length);
    REQUIRE(!memcmp(source,output,length));
    n=LZ4_compress_HC(source,compressed,length,bound,LZ4HC_CLEVEL_DEFAULT);
    REQUIRE(n>0 && LZ4_decompress_safe(compressed,output,n,length)==length);
    REQUIRE(!memcmp(source,output,length));
    LZ4_stream_t *stream=LZ4_createStream();
    REQUIRE(stream!=NULL);
    REQUIRE(LZ4_loadDict(stream,source,dictlen)==dictlen);
    n=LZ4_compress_fast_continue(stream,source+dictlen,compressed,dictlen,bound,1);
    REQUIRE(n>0);
    REQUIRE(LZ4_decompress_safe_usingDict(compressed,output,n,dictlen,source,dictlen)==dictlen);
    REQUIRE(!memcmp(source+dictlen,output,dictlen));
    REQUIRE(LZ4_freeStream(stream)==0);
    free(compressed);

    LZ4F_preferences_t prefs;
    memset(&prefs,0,sizeof(prefs));
    prefs.frameInfo.blockSizeID=LZ4F_max64KB;
    prefs.frameInfo.blockMode=LZ4F_blockLinked;
    prefs.frameInfo.contentChecksumFlag=LZ4F_contentChecksumEnabled;
    prefs.frameInfo.blockChecksumFlag=LZ4F_blockChecksumEnabled;
    prefs.frameInfo.contentSize=length;
    REQUIRE(LZ4F_getBlockSize(LZ4F_max64KB)==65536);
    size_t framebound=LZ4F_compressFrameBound(length,&prefs);
    REQUIRE(!LZ4F_isError(framebound));
    char *frame=(char*)malloc(framebound);
    REQUIRE(frame!=NULL);
    LZ4F_cctx *cctx=NULL;
    size_t rc=LZ4F_createCompressionContext(&cctx,LZ4F_VERSION);
    REQUIRE(!LZ4F_isError(rc));
    size_t used=LZ4F_compressBegin(cctx,frame,framebound,&prefs);
    REQUIRE(!LZ4F_isError(used));
    rc=LZ4F_compressUpdate(cctx,frame+used,framebound-used,source,70000,NULL);
    REQUIRE(!LZ4F_isError(rc)); used+=rc;
    rc=LZ4F_compressUpdate(cctx,frame+used,framebound-used,source+70000,70000,NULL);
    REQUIRE(!LZ4F_isError(rc)); used+=rc;
    rc=LZ4F_compressEnd(cctx,frame+used,framebound-used,NULL);
    REQUIRE(!LZ4F_isError(rc)); used+=rc;
    REQUIRE(!LZ4F_isError(LZ4F_freeCompressionContext(cctx)));

    LZ4F_dctx *dctx=NULL;
    rc=LZ4F_createDecompressionContext(&dctx,LZ4F_VERSION);
    REQUIRE(!LZ4F_isError(rc));
    size_t inpos=0,outpos=0;
    do {
        size_t in=used-inpos; if (in>501) in=501;
        size_t out=length-outpos;
        rc=LZ4F_decompress(dctx,output+outpos,&out,frame+inpos,&in,NULL);
        REQUIRE(!LZ4F_isError(rc));
        REQUIRE(in>0 || out>0);
        inpos+=in; outpos+=out;
    } while (rc!=0 && inpos<used);
    REQUIRE(rc==0 && inpos==used && outpos==length);
    REQUIRE(!memcmp(source,output,length));
    REQUIRE(!LZ4F_isError(LZ4F_freeDecompressionContext(dctx)));
    printf("PASS LZ4 bloc/HC/dictionnaire/frame lié et checksums : %zu octets pour %d\n",used,length);
    free(frame); free(output); free(source);
    return 0;
}
