/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <librtmp/rtmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"librtmp ligne %d : %s\n",__LINE__,#x); return 1; } } while(0)
int main(void)
{
    CHECK(RTMP_LibVersion()==0x020300 && RTMP_LIB_VERSION==0x020300);
    CHECK(unsetenv("LIBRTMP_CA_FILE")==0);
    RTMP *r=RTMP_Alloc();
    CHECK(r!=NULL);
    RTMP_Init(r);
    char url[]="rtmps://127.0.0.1:19350/fixture/stream";
    CHECK(RTMP_SetupURL(r,url) && r->Link.protocol==RTMP_PROTOCOL_RTMPS && r->Link.port==19350);
    /* Un profil TLS sans ancre explicite est refusé avant tout socket. */
    CHECK(!RTMP_Connect(r,NULL) && RTMP_Socket(r)==-1 && !RTMP_IsConnected(r));
    RTMP_Close(r);
    RTMP_Free(r);
    char value[]="PS4 Kit";
    AVal string={value,7};
    char encoded[16]={0};
    char *end=AMF_EncodeString(encoded,encoded+sizeof(encoded),&string);
    const unsigned char expected[]={2,0,7,'P','S','4',' ','K','i','t'};
    CHECK(end==encoded+sizeof(expected) && !memcmp(encoded,expected,sizeof(expected)));
    puts("librtmp 2.6, API 0x020300, AMF original, ancre absente refusée sans socket");
    return 0;
}
