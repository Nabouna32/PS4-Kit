/* SPDX-License-Identifier: MIT */
#include <lcms2.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    _Static_assert(sizeof(wchar_t)==2,"témoin UTF16 isolé");
    const char text[]="Texte Unicode ordinaire 🎵";
    cmsMLU *m=cmsMLUalloc(NULL,1);
    if(!m || !cmsMLUsetUTF8(m,"fr","FR",text)) return 1;
    char out[96]={0};
    wchar_t units[96]={0};
    if(cmsMLUgetUTF8(m,"fr","FR",out,sizeof(out))==0 || strcmp(out,text)) return 2;
    if(cmsMLUgetWide(m,"fr","FR",units,sizeof(units))==0) return 3;
    int pair=0;
    for(unsigned i=0;i<95 && units[i];i++)
        if(units[i]==0xd83c && units[i+1]==0xdfb5) pair=1;
    cmsMLUfree(m);
    if(!pair) return 4;
    puts("PASS MLU mémoire wchar16 : U+1F3B5 D83C DFB5, UTF8 exact");
    return 0;
}
