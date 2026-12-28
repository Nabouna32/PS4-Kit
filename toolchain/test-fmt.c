/* SPDX-License-Identifier: MIT */
#include <fmt/fmt-c.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    const fmt_arg args[]={
        {.type=fmt_int,.value.int_value=4294967297LL},
        {.type=fmt_cstring,.value.cstring="caf\xC3\xA9"},
        {.type=fmt_double,.value.double_value=3.5}
    };
    static const char expected[]="4294967297 caf\xC3\xA9 3.50";
    char out[64]={0};
    int n=fmt_vformat(out,sizeof(out),"{} {} {:.2f}",args,3);
    if(n!=(int)sizeof(expected)-1 || memcmp(out,expected,sizeof(expected)-1)) return 1;
    if(fmt_vprint(stdout,"fmt-c : {} {} {:.2f}\n",args,3)!=0) return 2;
    return 0;
}
