/* SPDX-License-Identifier: MIT */
#include <Lerc_c_api.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Échec LERC : %s\n", #expr); return 1; } } while (0)
enum { COLS=32, ROWS=24, PIXELS=COLS*ROWS, DEPTH=3, BANDS=2 };
int main(void)
{
    CHECK(LERC_VERSION_MAJOR == 4 && LERC_VERSION_MINOR == 3 && LERC_VERSION_PATCH == 1);
    uint16_t src[PIXELS*DEPTH], dst[PIXELS*DEPTH];
    unsigned char mask[PIXELS], decoded_mask[PIXELS], blob[65536];
    unsigned int length=0, written=0, info[11]={0};
    double range[3]={0};
    for (unsigned i=0;i<PIXELS;++i) {
        mask[i]=(unsigned char)(i % 7 != 0);
        for (unsigned c=0;c<DEPTH;++c)
            src[i*DEPTH+c]=(uint16_t)((i % COLS)*17+(i / COLS)*31+100*c);
    }
    CHECK(lerc_computeCompressedSize(src,3,DEPTH,COLS,ROWS,1,1,mask,0,&length)==0);
    CHECK(length > 0 && length <= sizeof(blob));
    CHECK(lerc_encode(src,3,DEPTH,COLS,ROWS,1,1,mask,0,blob,sizeof(blob),&written)==0 && written==length);
    CHECK(lerc_getBlobInfo(blob,written,info,range,11,3)==0);
    CHECK(info[1]==3 && info[2]==DEPTH && info[3]==COLS && info[4]==ROWS && info[5]==1 && info[7]==written && info[8]==1);
    CHECK(lerc_decode(blob,written,1,decoded_mask,DEPTH,COLS,ROWS,1,3,dst)==0);
    CHECK(memcmp(mask,decoded_mask,sizeof(mask))==0);
    for (unsigned i=0;i<PIXELS;++i)
        if (mask[i]) for (unsigned c=0;c<DEPTH;++c) CHECK(src[i*DEPTH+c]==dst[i*DEPTH+c]);
    printf("Entier RGB U16 et masque exacts : %u octets\n",written);
    float floats[PIXELS*BANDS], out[PIXELS*BANDS];
    double mins[BANDS], maxs[BANDS];
    for (unsigned b=0;b<BANDS;++b)
        for (unsigned i=0;i<PIXELS;++i) floats[b*PIXELS+i]=(float)b*100.0f+(float)(i%COLS)/11.0f+(float)(i/COLS)/7.0f;
    CHECK(lerc_computeCompressedSize(floats,6,1,COLS,ROWS,BANDS,0,NULL,0.01,&length)==0);
    CHECK(length > 0 && length <= sizeof(blob));
    CHECK(lerc_encode(floats,6,1,COLS,ROWS,BANDS,0,NULL,0.01,blob,sizeof(blob),&written)==0 && written==length);
    CHECK(lerc_getBlobInfo(blob,written,info,range,11,3)==0);
    CHECK(info[1]==6 && info[2]==1 && info[3]==COLS && info[4]==ROWS && info[5]==BANDS && range[2]<=0.01);
    CHECK(lerc_getDataRanges(blob,written,1,BANDS,mins,maxs)==0 && mins[0]<maxs[0] && maxs[0]<mins[1]);
    CHECK(lerc_decode(blob,written,0,NULL,1,COLS,ROWS,BANDS,6,out)==0);
    double maxerror=0;
    for (unsigned i=0;i<PIXELS*BANDS;++i) {
        double error=fabs((double)out[i]-floats[i]);
        CHECK(error<=0.01);
        if (error>maxerror) maxerror=error;
    }
    printf("Deux bandes flottantes : %u octets, erreur max %.6f\n",written,maxerror);
    return 0;
}
