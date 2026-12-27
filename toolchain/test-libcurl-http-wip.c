/* SPDX-License-Identifier: MIT */
/* WIP : fixture H2 incomplète, ne pas relancer sans diagnostic neuf (#361). */
/* Fixture HTTP/HTTPS locale exclusivement, contenu et certificat synthétiques. */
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
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <brotli/encode.h>
#include <zstd.h>
#include <zlib.h>
#include <nghttp2/nghttp2.h>

static const char payload[]="fixture-curl-PS4-Kit: données synthétiques";
static uint16_t http_port,tls_port;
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
        (((const struct sockaddr_in *)addr)->sin_port!=http_port &&
         ((const struct sockaddr_in *)addr)->sin_port!=tls_port)) {errno=EACCES; return -1;}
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
static int alpn(SSL *ssl,const unsigned char **out,unsigned char *outlen,
                const unsigned char *in,unsigned int inlen,void *arg)
{
    (void)ssl; (void)arg;
    static const unsigned char supported[]={2,'h','2'};
    unsigned char *selected=NULL;
    if(SSL_select_next_proto(&selected,outlen,supported,sizeof(supported),in,inlen)!=OPENSSL_NPN_NEGOTIATED)
        return SSL_TLSEXT_ERR_ALERT_FATAL;
    *out=selected; return SSL_TLSEXT_ERR_OK;
}
struct h2_state { size_t pos; int complete; };
static nghttp2_ssize h2_data(nghttp2_session *s,int32_t id,uint8_t *buf,size_t cap,
                            uint32_t *flags,nghttp2_data_source *src,void *user)
{
    (void)s; (void)id; (void)user;
    struct h2_state *st=src->ptr;
    size_t n=sizeof(payload)-1-st->pos;
    if(n>cap) n=cap;
    memcpy(buf,payload+st->pos,n); st->pos+=n;
    if(st->pos==sizeof(payload)-1) *flags|=NGHTTP2_DATA_FLAG_EOF;
    return (nghttp2_ssize)n;
}
static int h2_frame(nghttp2_session *s,const nghttp2_frame *frame,void *arg)
{
    if(frame->hd.type!=NGHTTP2_HEADERS || frame->headers.cat!=NGHTTP2_HCAT_REQUEST ||
       !(frame->hd.flags&NGHTTP2_FLAG_END_STREAM)) return 0;
    struct h2_state *st=arg;
    nghttp2_nv headers[]={
        {(uint8_t *)":status",(uint8_t *)"200",7,3,NGHTTP2_NV_FLAG_NONE},
        {(uint8_t *)"content-type",(uint8_t *)"text/plain",12,10,NGHTTP2_NV_FLAG_NONE}
    };
    nghttp2_data_provider2 provider; provider.source.ptr=st; provider.read_callback=h2_data;
    return nghttp2_submit_response2(s,frame->hd.stream_id,headers,2,&provider);
}
static int h2_closed(nghttp2_session *s,int32_t id,uint32_t err,void *arg)
{
    (void)s; (void)id;
    struct h2_state *st=arg;
    if(err!=NGHTTP2_NO_ERROR) return NGHTTP2_ERR_CALLBACK_FAILURE;
    st->complete=1; return 0;
}
static int ssl_send(SSL *ssl,const uint8_t *data,size_t len)
{
    while(len) { size_t n=0; if(!SSL_write_ex(ssl,data,len,&n) || !n) return -1; data+=n;len-=n; }
    return 0;
}
static int https_fixture(int listener,const char *cert,const char *key)
{
    int rc=-1,fd=-1;
    SSL_CTX *ctx=SSL_CTX_new(TLS_server_method());
    SSL *ssl=NULL;
    nghttp2_session_callbacks *cb=NULL;
    nghttp2_session *session=NULL;
    struct h2_state st={0};
    if(!ctx || !SSL_CTX_set_min_proto_version(ctx,TLS1_2_VERSION) ||
       SSL_CTX_use_certificate_file(ctx,cert,SSL_FILETYPE_PEM)!=1 ||
       SSL_CTX_use_PrivateKey_file(ctx,key,SSL_FILETYPE_PEM)!=1) goto out;
    SSL_CTX_set_alpn_select_cb(ctx,alpn,NULL);
    fd=accept4(listener,NULL,NULL,SOCK_CLOEXEC);
    if(fd<0) goto out;
    ssl=SSL_new(ctx);
    if(!ssl || SSL_set_fd(ssl,fd)!=1 || SSL_accept(ssl)!=1) goto out;
    fprintf(stderr,"fixture TLS handshake OK\n");
    if(nghttp2_session_callbacks_new(&cb)) goto out;
    nghttp2_session_callbacks_set_on_frame_recv_callback(cb,h2_frame);
    nghttp2_session_callbacks_set_on_stream_close_callback(cb,h2_closed);
    if(nghttp2_session_server_new(&session,cb,&st) ||
       nghttp2_submit_settings(session,NGHTTP2_FLAG_NONE,NULL,0)) goto out;
    for(unsigned iter=0;iter<100;++iter) {
        for(;;) {
            const uint8_t *p=NULL;
            nghttp2_ssize n=nghttp2_session_mem_send2(session,&p);
            if(n<0) { fprintf(stderr,"nghttp2 send: %s\n",nghttp2_strerror((int)n)); goto out; }
            if(!n) break;
            if(ssl_send(ssl,p,(size_t)n)) goto out;
            fprintf(stderr,"fixture send %lld\n",(long long)n);
        }
        if(st.complete) {
            if(nghttp2_submit_goaway(session,NGHTTP2_FLAG_NONE,
               nghttp2_session_get_last_proc_stream_id(session),NGHTTP2_NO_ERROR,NULL,0)) goto out;
            for(;;) {
                const uint8_t *p=NULL;
                nghttp2_ssize n=nghttp2_session_mem_send2(session,&p);
                if(n<0) { fprintf(stderr,"nghttp2 send: %s\n",nghttp2_strerror((int)n)); goto out; }
                if(!n) break;
                if(ssl_send(ssl,p,(size_t)n)) goto out;
            fprintf(stderr,"fixture send %lld\n",(long long)n);
            }
            if(SSL_shutdown(ssl)<0) goto out;
            rc=0; break;
        }
        uint8_t buf[4096]; size_t n=0;
        if(!SSL_read_ex(ssl,buf,sizeof(buf),&n) || !n) goto out;
        nghttp2_ssize got=nghttp2_session_mem_recv2(session,buf,n);
        fprintf(stderr,"fixture recv %zu parsed %lld\n",n,(long long)got);
        if(got!=(nghttp2_ssize)n) goto out;
    }
out:
    if(rc) ERR_print_errors_fp(stderr);
    if(session) nghttp2_session_del(session);
    if(cb) nghttp2_session_callbacks_del(cb);
    if(ssl) SSL_free(ssl);
    if(fd>=0) close(fd);
    if(ctx) SSL_CTX_free(ctx);
    return rc;
}
struct received {char data[128];size_t len;};
static size_t receive(char *p,size_t size,size_t count,void *arg)
{
    struct received *r=arg;
    size_t n=size*count;
    if(n>sizeof(r->data)-r->len) return 0;
    memcpy(r->data+r->len,p,n);r->len+=n;return n;
}
static int request(uint16_t port,const char *path,const char *cert)
{
    CURL *easy=curl_easy_init();
    if(!easy) return -1;
    char url[128]; struct received r={0};
    int n=snprintf(url,sizeof(url),"%s://127.0.0.1:%u%s",cert?"https":"http",ntohs(port),path);
    int rc=-1;
#define OPT(k,v) do { if(curl_easy_setopt(easy,k,v)!=CURLE_OK) goto out; } while(0)
    if(n<=0 || (size_t)n>=sizeof(url)) goto out;
    OPT(CURLOPT_URL,url);
    OPT(CURLOPT_NOPROXY,"*");
    OPT(CURLOPT_PROTOCOLS_STR,cert?"https":"http");
    OPT(CURLOPT_FOLLOWLOCATION,0L);
    OPT(CURLOPT_TIMEOUT_MS,3000L);
    OPT(CURLOPT_CONNECTTIMEOUT_MS,1500L);
    OPT(CURLOPT_NOSIGNAL,1L);
    OPT(CURLOPT_ACCEPT_ENCODING,"");
    OPT(CURLOPT_WRITEFUNCTION,receive);
    OPT(CURLOPT_WRITEDATA,&r);
    if(cert) {
        OPT(CURLOPT_CAINFO,cert);
        OPT(CURLOPT_VERBOSE,1L);
        OPT(CURLOPT_SSL_VERIFYPEER,1L);
        OPT(CURLOPT_SSL_VERIFYHOST,2L);
        OPT(CURLOPT_HTTP_VERSION,CURL_HTTP_VERSION_2TLS);
    } else if(!strcmp(path,"/basic")) {
        OPT(CURLOPT_HTTPAUTH,CURLAUTH_BASIC);
        OPT(CURLOPT_USERPWD,"fixture:synthetic-only");
    }
    CURLcode code=curl_easy_perform(easy);
    if(code!=CURLE_OK) {fprintf(stderr,"curl fixture : %s (%s)\n",path,curl_easy_strerror(code)); goto out;}
    long status=0,version=0,verify=-1;
    if(curl_easy_getinfo(easy,CURLINFO_RESPONSE_CODE,&status) || status!=200 ||
       r.len!=sizeof(payload)-1 || memcmp(r.data,payload,r.len)) goto out;
    if(cert && (curl_easy_getinfo(easy,CURLINFO_HTTP_VERSION,&version) || version!=CURL_HTTP_VERSION_2_0 ||
       curl_easy_getinfo(easy,CURLINFO_SSL_VERIFYRESULT,&verify) || verify!=0)) goto out;
    rc=0;
out:
    curl_easy_cleanup(easy);
    return rc;
#undef OPT
}
int main(int argc,char **argv)
{
    if(argc!=3) return 1;
    signal(SIGPIPE,SIG_IGN);
    int plain=listen_local(&http_port),tls=listen_local(&tls_port);
    if(plain<0 || tls<0) return 1;
    pid_t parent=getpid(),child=fork();
    if(child<0) return 1;
    if(!child) {
        if(prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(2);
        int ok=http_fixture(plain);
        close(plain);
        if(!ok) ok=https_fixture(tls,argv[1],argv[2]);
        close(tls);
        _exit(ok?1:0);
    }
    close(plain);close(tls);
    int rc=1;
    if(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK) {
        if(!request(http_port,"/br",NULL) && !request(http_port,"/zstd",NULL) &&
           !request(http_port,"/gzip",NULL) && !request(http_port,"/basic",NULL) &&
           !request(tls_port,"/h2",argv[1])) rc=0;
        curl_global_cleanup();
    }
    if(rc) kill(child,SIGTERM);
    int status;
    if(waitpid(child,&status,0)!=child || !WIFEXITED(status) || WEXITSTATUS(status)!=0) return 1;
    if(!rc) puts("curl : HTTP loopback br/zstd/gzip et Basic synthétique, HTTPS HTTP/2 ALPN, certificat vérifié");
    return rc;
}
