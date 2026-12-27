/* SPDX-License-Identifier: MIT */
/* Fixture HTTP/1.1 locale exclusivement, contenu original synthétique. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <curl/curl.h>
#include <brotli/encode.h>
#include <zstd.h>
#include <zlib.h>

static const char payload[]="fixture-curl-PS4-Kit: données synthétiques";
static uint16_t http_port;
int __real_bind(int,const struct sockaddr *,socklen_t);
int __real_connect(int,const struct sockaddr *,socklen_t);
int __wrap_bind(int fd,const struct sockaddr *addr,socklen_t len)
{
    if (len!=sizeof(struct sockaddr_in) || addr->sa_family!=AF_INET ||
        ((const struct sockaddr_in *)addr)->sin_addr.s_addr!=htonl(INADDR_LOOPBACK) ||
        ((const struct sockaddr_in *)addr)->sin_port) {errno=EACCES; return -1;}
    return __real_bind(fd,addr,len);
}
int __wrap_connect(int fd,const struct sockaddr *addr,socklen_t len)
{
    if (len!=sizeof(struct sockaddr_in) || addr->sa_family!=AF_INET ||
        ((const struct sockaddr_in *)addr)->sin_addr.s_addr!=htonl(INADDR_LOOPBACK) ||
        ((const struct sockaddr_in *)addr)->sin_port!=http_port) {errno=EACCES; return -1;}
    return __real_connect(fd,addr,len);
}
static int listen_local(uint16_t *port)
{
    int fd=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    socklen_t len=sizeof(addr);
    if (fd<0 || bind(fd,(struct sockaddr *)&addr,len) || listen(fd,4) ||
        getsockname(fd,(struct sockaddr *)&addr,&len) ||
        addr.sin_addr.s_addr!=htonl(INADDR_LOOPBACK) || !addr.sin_port) {
        if (fd>=0) close(fd);
        return -1;
    }
    *port=addr.sin_port;
    return fd;
}
static int write_all(int fd,const void *p,size_t n)
{
    const char *b=p;
    while(n) {
        ssize_t got=send(fd,b,n,MSG_NOSIGNAL);
        if(got<=0) return -1;
        b+=got; n-=(size_t)got;
    }
    return 0;
}
static int http_fixture(int listener)
{
    for (unsigned i=0;i<4;++i) {
        int fd=accept4(listener,NULL,NULL,SOCK_CLOEXEC);
        if(fd<0) return -1;
        char req[2048]={0}; size_t pos=0;
        while(!strstr(req,"\r\n\r\n") && pos<sizeof(req)-1) {
            ssize_t n=recv(fd,req+pos,sizeof(req)-1-pos,0);
            if(n<=0) {close(fd); return -1;}
            pos+=(size_t)n;
        }
        uint8_t bytes[512]; size_t n=sizeof(bytes);
        const char *enc=NULL;
        if(!strncmp(req,"GET /br ",8)) {
            enc="br";
            if(!BrotliEncoderCompress(5,BROTLI_DEFAULT_WINDOW,BROTLI_MODE_GENERIC,
               sizeof(payload)-1,(const uint8_t *)payload,&n,bytes)) {close(fd); return -1;}
        } else if(!strncmp(req,"GET /zstd ",10)) {
            enc="zstd"; n=ZSTD_compress(bytes,sizeof(bytes),payload,sizeof(payload)-1,3);
            if(ZSTD_isError(n)) {close(fd); return -1;}
        } else if(!strncmp(req,"GET /gzip ",10)) {
            enc="gzip";
            z_stream z={0};
            if(deflateInit2(&z,6,Z_DEFLATED,15+16,8,Z_DEFAULT_STRATEGY)!=Z_OK) {close(fd); return -1;}
            z.next_in=(Bytef *)payload; z.avail_in=sizeof(payload)-1;
            z.next_out=bytes; z.avail_out=sizeof(bytes);
            int ret=deflate(&z,Z_FINISH); n=z.total_out; deflateEnd(&z);
            if(ret!=Z_STREAM_END) {close(fd); return -1;}
        } else if(!strncmp(req,"GET /basic ",11) &&
                  strstr(req,"Authorization: Basic Zml4dHVyZTpzeW50aGV0aWMtb25seQ==\r\n")) {
            enc="identity"; n=sizeof(payload)-1; memcpy(bytes,payload,n);
        } else {close(fd); return -1;}
        char h[256];
        int len=snprintf(h,sizeof(h),"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Encoding: %s\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",enc,n);
        if(len<=0 || (size_t)len>=sizeof(h) || write_all(fd,h,(size_t)len) || write_all(fd,bytes,n)) {close(fd); return -1;}
        close(fd);
    }
    return 0;
}
struct received {char data[128];size_t len;};
static size_t receive(char *p,size_t size,size_t count,void *arg)
{
    struct received *r=arg;
    size_t n=size*count;
    if(n>sizeof(r->data)-r->len) return 0;
    memcpy(r->data+r->len,p,n);r->len+=n;return n;
}
static int request(uint16_t port,const char *path)
{
    CURL *easy=curl_easy_init();
    if(!easy) return -1;
    char url[128]; struct received r={0};
    int n=snprintf(url,sizeof(url),"http://127.0.0.1:%u%s",ntohs(port),path);
    int rc=-1;
#define OPT(k,v) do { if(curl_easy_setopt(easy,k,v)!=CURLE_OK) goto out; } while(0)
    if(n<=0 || (size_t)n>=sizeof(url)) goto out;
    OPT(CURLOPT_URL,url);
    OPT(CURLOPT_NOPROXY,"*");
    OPT(CURLOPT_PROTOCOLS_STR,"http");
    OPT(CURLOPT_HTTP_VERSION,CURL_HTTP_VERSION_1_1);
    OPT(CURLOPT_FOLLOWLOCATION,0L);
    OPT(CURLOPT_TIMEOUT_MS,3000L);
    OPT(CURLOPT_CONNECTTIMEOUT_MS,1500L);
    OPT(CURLOPT_NOSIGNAL,1L);
    OPT(CURLOPT_ACCEPT_ENCODING,"");
    OPT(CURLOPT_WRITEFUNCTION,receive);
    OPT(CURLOPT_WRITEDATA,&r);
    if(!strcmp(path,"/basic")) {
        OPT(CURLOPT_HTTPAUTH,CURLAUTH_BASIC);
        OPT(CURLOPT_USERPWD,"fixture:synthetic-only");
    }
    CURLcode code=curl_easy_perform(easy);
    if(code!=CURLE_OK) {fprintf(stderr,"curl fixture : %s (%s)\n",path,curl_easy_strerror(code)); goto out;}
    long status=0,version=0;
    if(curl_easy_getinfo(easy,CURLINFO_RESPONSE_CODE,&status) || status!=200 ||
       r.len!=sizeof(payload)-1 || memcmp(r.data,payload,r.len)) goto out;
    if(curl_easy_getinfo(easy,CURLINFO_HTTP_VERSION,&version) || version!=CURL_HTTP_VERSION_1_1) goto out;
    rc=0;
out:
    curl_easy_cleanup(easy);
    return rc;
#undef OPT
}
int main(void)
{
    signal(SIGPIPE,SIG_IGN);
    int listener=listen_local(&http_port);
    if(listener<0) return 1;
    pid_t parent=getpid(),child=fork();
    if(child<0) {close(listener);return 1;}
    if(!child) {
        if(prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(2);
        int rc=http_fixture(listener);
        close(listener);_exit(rc?1:0);
    }
    close(listener);
    int rc=1;
    if(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK) {
        if(!request(http_port,"/br") && !request(http_port,"/zstd") &&
           !request(http_port,"/gzip") && !request(http_port,"/basic")) rc=0;
        curl_global_cleanup();
    }
    if(rc) kill(child,SIGTERM);
    int status;
    if(waitpid(child,&status,0)!=child || !WIFEXITED(status) || WEXITSTATUS(status)) return 1;
    if(!rc) puts("curl HTTP/1.1 200 : Brotli, Zstd, gzip et Basic synthétique ; quatre connexions locales");
    return rc;
}
