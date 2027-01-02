// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <iconv.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#ifdef __ORBIS__
#include <orbis/libkernel.h>
#ifndef BUILD_ID
#error BUILD_ID required
#endif
#else
#define BUILD_ID "host"
#endif

struct witness {
    const char *encoding,*source,*expected;
    size_t input_size,output_size;
    bool non_ascii;
};
#define VECTOR(name,in,out,nonascii) {name,in,out,sizeof(in)-1,sizeof(out)-1,nonascii}
// Ordered explicit tokens: VLC Android TV 1254d0d, arrays.xml. Each
// non-ASCII input was encoded and decoded with the independent host iconv.
// ISO-2022-TW has only an ASCII witness; do not claim a character mapping.
static const struct witness tests[]={
    VECTOR("UTF-8","\xc3\xa9","\xc3\xa9",true),
    VECTOR("UTF-16","\xff\xfe\xe9\x00","\xc3\xa9",true),
    VECTOR("UTF-16BE","\x00\xe9","\xc3\xa9",true),
    VECTOR("UTF-16LE","\xe9\x00","\xc3\xa9",true),
    VECTOR("GB18030","\xd6\xd0","\xe4\xb8\xad",true),
    VECTOR("ISO-8859-15","\xa4","\xe2\x82\xac",true),
    VECTOR("Windows-1252","\x80","\xe2\x82\xac",true),
    VECTOR("IBM850","\x82","\xc3\xa9",true),
    VECTOR("ISO-8859-2","\xa3","\xc5\x81",true),
    VECTOR("Windows-1250","\xa3","\xc5\x81",true),
    VECTOR("ISO-8859-3","\xe6","\xc4\x89",true),
    VECTOR("ISO-8859-10","\xc0","\xc4\x80",true),
    VECTOR("Windows-1251","\xcf\xf0\xe8\xe2\xe5\xf2","\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82",true),
    VECTOR("KOI8-R","\xf0\xd2\xc9\xd7\xc5\xd4","\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82",true),
    VECTOR("KOI8-U","\xb7","\xd0\x87",true),
    VECTOR("ISO-8859-6","\xc7","\xd8\xa7",true),
    VECTOR("Windows-1256","\xc7","\xd8\xa7",true),
    VECTOR("ISO-8859-7","\xd9","\xce\xa9",true),
    VECTOR("Windows-1253","\xd9","\xce\xa9",true),
    VECTOR("ISO-8859-8","\xe0","\xd7\x90",true),
    VECTOR("Windows-1255","\xe0","\xd7\x90",true),
    VECTOR("ISO-8859-9","\xd0","\xc4\x9e",true),
    VECTOR("Windows-1254","\xd0","\xc4\x9e",true),
    VECTOR("ISO-8859-11","\xa1","\xe0\xb8\x81",true),
    VECTOR("Windows-874","\xa1","\xe0\xb8\x81",true),
    VECTOR("ISO-8859-13","\xc2","\xc4\x80",true),
    VECTOR("Windows-1257","\xc2","\xc4\x80",true),
    VECTOR("ISO-8859-14","\xf0","\xc5\xb5",true),
    VECTOR("ISO-8859-16","\xaa","\xc8\x98",true),
    VECTOR("ISO-2022-CN-EXT","\x1b\x24\x29\x41\x0e\x56\x50\x0f","\xe4\xb8\xad",true),
    VECTOR("EUC-CN","\xd6\xd0","\xe4\xb8\xad",true),
    VECTOR("ISO-2022-JP-2","\x1b\x24\x42\x46\x7c\x1b\x28\x42","\xe6\x97\xa5",true),
    VECTOR("EUC-JP","\xc6\xfc","\xe6\x97\xa5",true),
    VECTOR("Shift_JIS","\x93\xfa","\xe6\x97\xa5",true),
    VECTOR("CP949","\xc7\xd1","\xed\x95\x9c",true),
    VECTOR("ISO-2022-KR","\x1b\x24\x29\x43\x0e\x47\x51\x0f","\xed\x95\x9c",true),
    VECTOR("Big5","\xa4\xa4","\xe4\xb8\xad",true),
    VECTOR("ISO-2022-TW","A","A",false),
    VECTOR("Big5-HKSCS","\xad\xbb","\xe9\xa6\x99",true),
    VECTOR("VISCII","\xd5","\xe1\xba\xa1",true),
    VECTOR("Windows-1258","\xe3","\xc4\x83",true),
};
#undef VECTOR
_Static_assert(sizeof tests/sizeof tests[0]==41,"official explicit encodings");

static void report(const char *fmt,...)
{
    char line[256];
    va_list ap;va_start(ap,fmt);
    const int n=vsnprintf(line,sizeof line,fmt,ap);
    va_end(ap);
    if(n<0||(size_t)n>=sizeof line)return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0,line);
#else
    fputs(line,stdout);
#endif
}

enum result { EXACT, UNAVAILABLE, INVALID };
static enum result convert(const struct witness *test)
{
    errno=0;
    iconv_t cd=iconv_open("UTF-8",test->encoding);
    if(cd==(iconv_t)-1) {
        const int error=errno;
        report("ICONV encoding=%s open=0 errno=%d status=%s non_ascii=%d\n",
               test->encoding,error,error==EINVAL?"unavailable":"error",test->non_ascii);
        return error==EINVAL?UNAVAILABLE:INVALID;
    }
    struct {uint32_t before; char data[64]; uint32_t after;} output={
        .before=UINT32_C(0x13572468),.after=UINT32_C(0x24681357)
    };
    char input[32];
    if(test->input_size>sizeof input) {(void)iconv_close(cd);return INVALID;}
    memcpy(input,test->source,test->input_size);
    char *in=input,*out=output.data;
    size_t left=test->input_size,room=sizeof output.data;
    errno=0;
    const size_t converted=iconv(cd,&in,&left,&out,&room);
    int error=converted==(size_t)-1?errno:0;
    // Some converters buffer the final character to compose diacritics.
    // Finish the stream according to iconv's standard reset/flush contract.
    const size_t flushed=converted==(size_t)-1?(size_t)-1:iconv(cd,NULL,NULL,&out,&room);
    if(converted!=(size_t)-1&&flushed==(size_t)-1)error=errno;
    const int close_rc=iconv_close(cd);
    const bool guard=output.before==UINT32_C(0x13572468)&&output.after==UINT32_C(0x24681357);
    const bool valid=converted==0&&flushed==0&&left==0&&room<=sizeof output.data&&
        sizeof output.data-room==test->output_size&&guard&&close_rc==0&&
        !memcmp(output.data,test->expected,test->output_size);
    report("ICONV encoding=%s open=1 remaining=%zu bytes=%zu errno=%d close=%d guard=%d non_ascii=%d valid=%d\n",
           test->encoding,left,room<=sizeof output.data?sizeof output.data-room:0,error,close_rc,guard,test->non_ascii,valid);
    return valid?EXACT:INVALID;
}

static bool error_case(const char *name,const char *bytes,size_t size,size_t room,int expected_errno)
{
    iconv_t cd=iconv_open("UTF-8","UTF-8");
    if(cd==(iconv_t)-1) {report("ICONV_ERROR %s open=0 valid=0\n",name);return false;}
    char input[8],output[8]={0};
    memcpy(input,bytes,size);
    char *in=input,*out=output;
    size_t left=size;
    const size_t original_room=room;
    errno=0;
    const size_t rc=iconv(cd,&in,&left,&out,&room);
    const int error=errno,closed=iconv_close(cd);
    const bool ok=rc==(size_t)-1&&error==expected_errno&&left==size&&
                  room==original_room&&in==input&&out==output&&closed==0;
    report("ICONV_ERROR %s errno=%d expected=%d valid=%d\n",name,error,expected_errno,ok);
    return ok;
}

int main(void)
{
    report("ICONV_REPERTOIRE BEGIN build=%s count=%zu\n",BUILD_ID,sizeof tests/sizeof tests[0]);
    unsigned exact=0,unavailable=0,invalid=0,limited=0;
    bool key_vectors=true;
    for(size_t i=0;i<sizeof tests/sizeof tests[0];++i) {
        const enum result result=convert(&tests[i]);
        if(result==EXACT) {++exact;if(!tests[i].non_ascii)++limited;}
        else if(result==UNAVAILABLE)++unavailable;
        else ++invalid;
        if(!strcmp(tests[i].encoding,"UTF-8")||!strcmp(tests[i].encoding,"Windows-1251")||
           !strcmp(tests[i].encoding,"Windows-1252"))key_vectors=key_vectors&&result==EXACT;
    }
    const bool bad=error_case("invalid","\xff",1,8,EILSEQ);
    const bool incomplete=error_case("incomplete","\xc3",1,8,EINVAL);
    const bool full=error_case("output-full","A",1,0,E2BIG);
    const bool valid=invalid==0&&key_vectors&&bad&&incomplete&&full;
    report("ICONV_REPERTOIRE END exact=%u unavailable=%u invalid=%u ascii_only=%u core=%d errors=%d coverage_complete=%d valid=%d\n",
           exact,unavailable,invalid,limited,key_vectors,bad&&incomplete&&full,exact==41&&limited==0,valid);
    return valid?0:1;
}
