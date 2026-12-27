/* SPDX-License-Identifier: MIT */
#include <fribidi.h>
#include <stdio.h>
#include <string.h>
static int maps(const FriBidiStrIndex *l2v,const FriBidiStrIndex *v2l,FriBidiStrIndex n)
{
    for(FriBidiStrIndex i=0;i<n;++i)
        if(l2v[i]<0 || l2v[i]>=n || v2l[l2v[i]]!=i) return 0;
    return 1;
}
int main(void)
{
    const FriBidiChar logical[]={ 'a','b','c',' ',0x05d0,0x05d1,0x05d2,' ','1','2' };
    const FriBidiChar expected[]={ 'a','b','c',' ','1','2',' ',0x05d2,0x05d1,0x05d0 };
    FriBidiChar visual[10]; FriBidiStrIndex l2v[10],v2l[10]; FriBidiLevel levels[10];
    FriBidiParType dir=FRIBIDI_PAR_LTR;
    if(sizeof(FriBidiChar)!=4 || strcmp(fribidi_unicode_version,"18.0.0") ||
       !strstr(fribidi_version_info,"1.0.18")) return 1;
    FriBidiLevel level=fribidi_log2vis(logical,10,&dir,visual,l2v,v2l,levels);
    if(!level || dir!=FRIBIDI_PAR_LTR || memcmp(visual,expected,sizeof expected) || !maps(l2v,v2l,10)) return 2;
    const FriBidiChar arabic[]={0x0633,0x0644,0x0627,0x0645,' ','(', '1','2',')'};
    dir=FRIBIDI_PAR_ON;
    level=fribidi_log2vis(arabic,9,&dir,visual,l2v,v2l,levels);
    if(!level || !FRIBIDI_IS_RTL(dir) || !maps(l2v,v2l,9) || l2v[6]+1!=l2v[7]) return 3;
    FriBidiChar mirrored=0;
    if(!fribidi_get_mirror_char('(',&mirrored) || mirrored!=')') return 4;
    printf("FriBidi 1.0.18 Unicode %s : Hebrew/Latin chiffres exacts, arabe RTL, maps et parentheses OK\n",fribidi_unicode_version);
    return 0;
}
