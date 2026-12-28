/* SPDX-License-Identifier: MIT */
#include <lcms2.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
// MLU ICC synthétique valide : deux traductions partagent une chaîne,
// une troisième référence son suffixe, après une paire UTF16.
static int shared_mlu(void)
{
    const uint8_t tag[] = {
        'm','l','u','c',0,0,0,0, 0,0,0,3, 0,0,0,12,
        'f','r','F','R',0,0,0,6,0,0,0,52,
        'e','n','U','S',0,0,0,2,0,0,0,56,
        'e','s','E','S',0,0,0,6,0,0,0,52,
        0xd8,0x3c,0xdf,0xb5,0,0x41
    };
    cmsHPROFILE source=cmsCreate_sRGBProfile();
    REQUIRE(source && cmsWriteRawTag(source,cmsSigProfileDescriptionTag,tag,sizeof(tag)));
    cmsUInt32Number size=0;
    REQUIRE(cmsSaveProfileToMem(source,NULL,&size));
    void *bytes=malloc(size);
    REQUIRE(bytes && cmsSaveProfileToMem(source,bytes,&size));
    cmsCloseProfile(source);
    cmsHPROFILE restored=cmsOpenProfileFromMem(bytes,size);
    REQUIRE(restored);
    cmsMLU *mlu=(cmsMLU*)cmsReadTag(restored,cmsSigProfileDescriptionTag);
    REQUIRE(mlu);
    char text[32]={0};
    REQUIRE(cmsMLUgetUTF8(mlu,"fr","FR",text,sizeof(text)) && !strcmp(text,"🎵A"));
    REQUIRE(cmsMLUgetUTF8(mlu,"en","US",text,sizeof(text)) && !strcmp(text,"A"));
    REQUIRE(cmsMLUgetUTF8(mlu,"es","ES",text,sizeof(text)) && !strcmp(text,"🎵A"));
    // Duplication et réécriture du type cuit, dans un autre profil original.
    cmsMLU *copy=cmsMLUdup(mlu);
    REQUIRE(copy);
    cmsCloseProfile(restored);
    free(bytes);
    source=cmsCreate_sRGBProfile();
    REQUIRE(source && cmsWriteTag(source,cmsSigProfileDescriptionTag,copy));
    cmsMLUfree(copy);
    size=0;
    REQUIRE(cmsSaveProfileToMem(source,NULL,&size));
    bytes=malloc(size);
    REQUIRE(bytes && cmsSaveProfileToMem(source,bytes,&size));
    cmsCloseProfile(source);
    restored=cmsOpenProfileFromMem(bytes,size);
    REQUIRE(restored);
    mlu=(cmsMLU*)cmsReadTag(restored,cmsSigProfileDescriptionTag);
    REQUIRE(mlu);
    REQUIRE(cmsMLUgetUTF8(mlu,"fr","FR",text,sizeof(text)) && !strcmp(text,"🎵A"));
    REQUIRE(cmsMLUgetUTF8(mlu,"en","US",text,sizeof(text)) && !strcmp(text,"A"));
    REQUIRE(cmsMLUgetUTF8(mlu,"es","ES",text,sizeof(text)) && !strcmp(text,"🎵A"));
    cmsCloseProfile(restored);
    free(bytes);
    puts("PASS MLU ICC partagé/suffixe, copie, sérialisation Unicode");
    return 0;
}

int main(void)
{
#if defined(__ORBIS__)
#if defined(__cplusplus)
    static_assert(sizeof(wchar_t)==2,"Orbis UTF16");
#else
    _Static_assert(sizeof(wchar_t)==2,"Orbis UTF16");
#endif
#endif
    REQUIRE(cmsGetEncodedCMMversion()==2200 && LCMS_VERSION==2200);
    cmsHPROFILE srgb=cmsCreate_sRGBProfile();
    cmsHPROFILE lab=cmsCreateLab4Profile(NULL);
    REQUIRE(srgb && lab);
    cmsMLU *desc=cmsMLUalloc(NULL,2);
    REQUIRE(desc!=NULL);
    const char supplementary[]="Profil synthétique café 日本語 🎵";
    const char text[]="Profil synthétique café 日本語";
    char direct[128]={0};
    REQUIRE(cmsMLUsetUTF8(desc,"es","ES",supplementary));
    REQUIRE(cmsMLUgetUTF8(desc,"es","ES",direct,sizeof(direct))>0);
    REQUIRE(!strcmp(direct,supplementary));
    cmsMLUfree(desc);
    desc=cmsMLUalloc(NULL,3);
    REQUIRE(desc!=NULL);
    REQUIRE(cmsMLUsetUTF8(desc,"es","ES",supplementary));
    REQUIRE(cmsMLUsetUTF8(desc,"fr","FR",text));
    const wchar_t wide[]=L"Couleur café 日本語";
    REQUIRE(cmsMLUsetWide(desc,"en","US",wide));
    REQUIRE(cmsWriteTag(srgb,cmsSigProfileDescriptionTag,desc));
    cmsMLUfree(desc);
    cmsUInt32Number length=0;
    REQUIRE(cmsSaveProfileToMem(srgb,NULL,&length) && length>128);
    void *profile=malloc(length);
    REQUIRE(profile && cmsSaveProfileToMem(srgb,profile,&length));
    cmsHPROFILE restored=cmsOpenProfileFromMem(profile,length);
    REQUIRE(restored && cmsGetColorSpace(restored)==cmsSigRgbData);
    cmsMLU *restored_desc=(cmsMLU*)cmsReadTag(restored,cmsSigProfileDescriptionTag);
    REQUIRE(restored_desc!=NULL);
    char utf8[128]={0};
    REQUIRE(cmsMLUgetUTF8(restored_desc,"fr","FR",utf8,sizeof(utf8))>0);
    REQUIRE(!strcmp(utf8,text));
    REQUIRE(cmsMLUgetUTF8(restored_desc,"es","ES",utf8,sizeof(utf8))>0);
    REQUIRE(!strcmp(utf8,supplementary));
    wchar_t restored_wide[64]={0};
    REQUIRE(cmsMLUgetWide(restored_desc,"en","US",restored_wide,sizeof(restored_wide))>0);
    REQUIRE(!memcmp(wide,restored_wide,sizeof(wide)));
    cmsHTRANSFORM forward=cmsCreateTransform(restored,TYPE_RGB_8,lab,TYPE_Lab_DBL,INTENT_RELATIVE_COLORIMETRIC,0);
    cmsHTRANSFORM reverse=cmsCreateTransform(lab,TYPE_Lab_DBL,restored,TYPE_RGB_8,INTENT_RELATIVE_COLORIMETRIC,0);
    REQUIRE(forward && reverse);
    const uint8_t rgb[][3]={{0,0,0},{255,255,255},{255,0,0},{0,128,255},{80,140,200},{128,128,128}};
    cmsCIELab values[6];
    uint8_t roundtrip[6][3];
    cmsDoTransform(forward,rgb,values,6);
    cmsDoTransform(reverse,values,roundtrip,6);
    REQUIRE(fabs(values[0].L)<0.2 && fabs(values[1].L-100.0)<0.2 &&
            fabs(values[1].a)<0.5 && fabs(values[1].b)<0.5);
    for(unsigned i=0;i<6;i++) {
        REQUIRE(isfinite(values[i].L) && isfinite(values[i].a) && isfinite(values[i].b));
        for(unsigned j=0;j<3;j++) REQUIRE(abs((int)rgb[i][j]-(int)roundtrip[i][j])<=2);
    }
    printf("PASS ICC mémoire %u octets, MLU UTF8/wide, RGB-Lab-RGB erreur <=2, wchar=%zu\n",
           (unsigned)length,sizeof(wchar_t)*8);
    cmsDeleteTransform(reverse);
    cmsDeleteTransform(forward);
    cmsCloseProfile(restored);
    free(profile);
    cmsCloseProfile(lab);
    cmsCloseProfile(srgb);
    REQUIRE(shared_mlu()==0);
    return 0;
}
