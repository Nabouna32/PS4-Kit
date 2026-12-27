/* SPDX-License-Identifier: MIT */
/* Flux synthétiques, compression et décompression ordinaires. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <brotli/encode.h>
#include <brotli/decode.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"Brotli : %s\n",#e); return 1; } } while (0)
int main(void)
{
    static uint8_t input[8192], compressed[16384], decoded[8192];
    for (size_t i=0;i<sizeof(input);++i) input[i]=(uint8_t)((i/64+i%17)%251);
    CHECK(BrotliEncoderVersion()==0x01002001u && BrotliDecoderVersion()==0x01002001u);
    size_t n=BrotliEncoderMaxCompressedSize(sizeof(input));
    CHECK(n>0 && n<=sizeof(compressed));
    CHECK(BrotliEncoderCompress(5,BROTLI_DEFAULT_WINDOW,BROTLI_MODE_GENERIC,
                                sizeof(input),input,&n,compressed)==BROTLI_TRUE);
    size_t out=sizeof(decoded);
    CHECK(BrotliDecoderDecompress(n,compressed,&out,decoded)==BROTLI_DECODER_RESULT_SUCCESS &&
          out==sizeof(input) && !memcmp(input,decoded,out));
    /* Petit contenu vide, contract one-shot. */
    n=sizeof(compressed);
    CHECK(BrotliEncoderCompress(4,BROTLI_DEFAULT_WINDOW,BROTLI_MODE_GENERIC,
                                0,input,&n,compressed)==BROTLI_TRUE);
    out=sizeof(decoded);
    CHECK(BrotliDecoderDecompress(n,compressed,&out,decoded)==BROTLI_DECODER_RESULT_SUCCESS && out==0);

    BrotliEncoderState *enc=BrotliEncoderCreateInstance(NULL,NULL,NULL);
    CHECK(enc);
    CHECK(BrotliEncoderSetParameter(enc,BROTLI_PARAM_QUALITY,5)==BROTLI_TRUE);
    size_t pos=0,produced=0;
    for (unsigned iter=0;!BrotliEncoderIsFinished(enc) && iter<2048;++iter) {
        size_t in=sizeof(input)-pos;
        if (in>127) in=127;
        size_t avail=in,cap=sizeof(compressed)-produced;
        if (cap>31) cap=31;
        size_t room=cap;
        const uint8_t *next=input+pos;
        uint8_t *dst=compressed+produced;
        BrotliEncoderOperation op=pos+in==sizeof(input)?BROTLI_OPERATION_FINISH:BROTLI_OPERATION_PROCESS;
        CHECK(cap>0 && BrotliEncoderCompressStream(enc,op,&avail,&next,&room,&dst,NULL)==BROTLI_TRUE);
        pos+=in-avail; produced+=cap-room;
    }
    CHECK(BrotliEncoderIsFinished(enc) && pos==sizeof(input) && produced>0);
    BrotliEncoderDestroyInstance(enc);

    BrotliDecoderState *dec=BrotliDecoderCreateInstance(NULL,NULL,NULL);
    CHECK(dec);
    pos=0; out=0;
    BrotliDecoderResult result=BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT;
    /* Une petite capacité supplémentaire laisse la fin de flux être traitée
       même si tous les octets de données ont été produits. */
    uint8_t end_byte=0;
    for (unsigned iter=0;result!=BROTLI_DECODER_RESULT_SUCCESS && iter<2048;++iter) {
        size_t in=produced-pos;
        if (in>7) in=7;
        size_t avail=in,cap=sizeof(decoded)-out;
        if (cap>29) cap=29;
        size_t room=cap?cap:1;
        size_t initial=room;
        const uint8_t *next=compressed+pos;
        uint8_t *dst=cap?decoded+out:&end_byte;
        result=BrotliDecoderDecompressStream(dec,&avail,&next,&room,&dst,NULL);
        CHECK(result!=BROTLI_DECODER_RESULT_ERROR);
        pos+=in-avail;
        CHECK(cap || room==initial);
        out+=initial-room;
    }
    CHECK(result==BROTLI_DECODER_RESULT_SUCCESS && pos==produced &&
          out==sizeof(input) && !memcmp(input,decoded,out));
    BrotliDecoderDestroyInstance(dec);
    puts("Brotli 1.2.1 : flux synthétiques one-shot, vide et streaming identiques");
    return 0;
}
