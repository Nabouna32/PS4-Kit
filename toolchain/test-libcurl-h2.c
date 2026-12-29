/* SPDX-License-Identifier: MIT */
/* Témoin positif H2 indépendant, boucle locale et fermeture progressive. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include <curl/curl.h>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <brotli/encode.h>
#include <nghttp2/nghttp2.h>
static const char payload[]="PS4 Kit HTTP/2 : contenu original synthétique";
static uint16_t port;
int __real_bind(int,const struct sockaddr *,socklen_t);
int __real_connect(int,const struct sockaddr *,socklen_t);
static int loopback(const struct sockaddr *addr,socklen_t len,uint16_t expected)
{
    return len==sizeof(struct sockaddr_in) && addr->sa_family==AF_INET &&
        ((const struct sockaddr_in *)addr)->sin_addr.s_addr==htonl(INADDR_LOOPBACK) &&
        ((const struct sockaddr_in *)addr)->sin_port==expected;
}
int __wrap_bind(int fd,const struct sockaddr *addr,socklen_t len)
{
    if(!loopback(addr,len,0)) {errno=EACCES;return -1;}
    return __real_bind(fd,addr,len);
}
int __wrap_connect(int fd,const struct sockaddr *addr,socklen_t len)
{
    if(!loopback(addr,len,port)) {errno=EACCES;return -1;}
    return __real_connect(fd,addr,len);
}
static int listener_local(void)
{
    int fd=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    socklen_t len=sizeof(addr);
    if(fd<0 || bind(fd,(struct sockaddr *)&addr,len) || listen(fd,1) ||
       getsockname(fd,(struct sockaddr *)&addr,&len) ||
       addr.sin_addr.s_addr!=htonl(INADDR_LOOPBACK) || !addr.sin_port) {
        if(fd>=0) close(fd);
        return -1;
    }
    port=addr.sin_port; return fd;
}
struct fixture {
    int fd; SSL *ssl;
    uint8_t bytes[256]; size_t length,pos;
    int32_t stream; int complete,requests;
};
static int transport_write(struct fixture *f,const uint8_t *p,size_t n)
{
    while(n) {
        size_t sent=0;
        if(f->ssl) {
            if(!SSL_write_ex(f->ssl,p,n,&sent) || !sent) return -1;
        } else {
            ssize_t r=send(f->fd,p,n,MSG_NOSIGNAL);
            if(r<=0) return -1;
            sent=(size_t)r;
        }
        p+=sent;n-=sent;
    }
    return 0;
}
static nghttp2_ssize body(nghttp2_session *session,int32_t id,uint8_t *buf,size_t cap,
                          uint32_t *flags,nghttp2_data_source *src,void *user)
{
    (void)session;(void)id;(void)user;
    struct fixture *f=src->ptr;
    size_t n=f->length-f->pos;
    if(n>cap) n=cap;
    memcpy(buf,f->bytes+f->pos,n);f->pos+=n;
    if(f->pos==f->length) *flags|=NGHTTP2_DATA_FLAG_EOF;
    return (nghttp2_ssize)n;
}
static int on_request(nghttp2_session *session,const nghttp2_frame *frame,void *user)
{
    struct fixture *f=user;
    if(frame->hd.type!=NGHTTP2_HEADERS || frame->headers.cat!=NGHTTP2_HCAT_REQUEST ||
       !(frame->hd.flags&NGHTTP2_FLAG_END_STREAM)) return 0;
    if(++f->requests!=1) return NGHTTP2_ERR_CALLBACK_FAILURE;
    f->stream=frame->hd.stream_id;
    char length[32];int n=snprintf(length,sizeof(length),"%zu",f->length);
    if(n<=0 || (size_t)n>=sizeof(length)) return NGHTTP2_ERR_CALLBACK_FAILURE;
    nghttp2_nv headers[]={
        {(uint8_t *)":status",(uint8_t *)"200",7,3,NGHTTP2_NV_FLAG_NONE},
        {(uint8_t *)"content-encoding",(uint8_t *)"br",16,2,NGHTTP2_NV_FLAG_NONE},
        {(uint8_t *)"content-length",(uint8_t *)length,14,(size_t)n,NGHTTP2_NV_FLAG_NONE}
    };
    nghttp2_data_provider2 provider={0};provider.source.ptr=f;provider.read_callback=body;
    return nghttp2_submit_response2(session,f->stream,headers,3,&provider);
}
static int on_close(nghttp2_session *session,int32_t id,uint32_t err,void *user)
{
    (void)session;struct fixture *f=user;
    if(id!=f->stream || err!=NGHTTP2_NO_ERROR) return NGHTTP2_ERR_CALLBACK_FAILURE;
    f->complete=1;return 0;
}
static int flush(nghttp2_session *session,struct fixture *f)
{
    uint8_t frames[8192];
    size_t used=0;
    int goaway=0;
    for (;;) {
        const uint8_t *p=NULL;
        nghttp2_ssize n=nghttp2_session_mem_send2(session,&p);
        if(n<0 || (size_t)n>sizeof(frames)-used) return -1;
        if(n==0) {
            if(f->complete && !goaway) {
                if(nghttp2_submit_goaway(session,NGHTTP2_FLAG_NONE,f->stream,NGHTTP2_NO_ERROR,NULL,0)) return -1;
                goaway=1;
                continue;
            }
            break;
        }
        memcpy(frames+used,p,(size_t)n);used+=(size_t)n;
    }
    /* Les trames HEADERS/DATA/GOAWAY du dernier flux sont livrées ensemble,
       plutôt que de laisser un GOAWAY encore en attente dans le socket. */
    return used ? transport_write(f,frames,used) : 0;
}
static int alpn(SSL *ssl,const unsigned char **out,unsigned char *outlen,
                const unsigned char *in,unsigned int inlen,void *arg)
{
    (void)ssl;(void)arg;
    static const unsigned char supported[]={2,'h','2'};
    unsigned char *selected=NULL;
    if(SSL_select_next_proto(&selected,outlen,supported,sizeof(supported),in,inlen)!=OPENSSL_NPN_NEGOTIATED)
        return SSL_TLSEXT_ERR_ALERT_FATAL;
    *out=selected;return SSL_TLSEXT_ERR_OK;
}
static int serve(int listener,int tls,const char *cert,const char *key)
{
    int rc=1;
    struct fixture f={.fd=-1,.length=sizeof(f.bytes)};
    SSL_CTX *ctx=NULL;nghttp2_session_callbacks *cb=NULL;nghttp2_session *session=NULL;
    struct timeval timeout={.tv_sec=3};
    if(!BrotliEncoderCompress(5,BROTLI_DEFAULT_WINDOW,BROTLI_MODE_GENERIC,
       sizeof(payload)-1,(const uint8_t *)payload,&f.length,f.bytes)) goto out;
    f.fd=accept4(listener,NULL,NULL,SOCK_CLOEXEC);
    if(f.fd<0 || setsockopt(f.fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout)) ||
       setsockopt(f.fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout))) goto out;
    if(tls) {
        ctx=SSL_CTX_new(TLS_server_method());
        if(!ctx || !SSL_CTX_set_min_proto_version(ctx,TLS1_3_VERSION) ||
           SSL_CTX_use_certificate_file(ctx,cert,SSL_FILETYPE_PEM)!=1 ||
           SSL_CTX_use_PrivateKey_file(ctx,key,SSL_FILETYPE_PEM)!=1) goto out;
        SSL_CTX_set_alpn_select_cb(ctx,alpn,NULL);
        f.ssl=SSL_new(ctx);
        if(!f.ssl || SSL_set_fd(f.ssl,f.fd)!=1 || SSL_accept(f.ssl)!=1) goto out;
    }
    if(nghttp2_session_callbacks_new(&cb)) goto out;
    nghttp2_session_callbacks_set_on_frame_recv_callback(cb,on_request);
    nghttp2_session_callbacks_set_on_stream_close_callback(cb,on_close);
    if(nghttp2_session_server_new(&session,cb,&f) ||
       nghttp2_submit_settings(session,NGHTTP2_FLAG_NONE,NULL,0)) goto out;
    for(unsigned reads=0;reads<128 && !f.complete;reads++) {
        if(flush(session,&f)) goto out;
        if(f.complete) break;
        uint8_t buf[4096];size_t n=0;
        if(f.ssl) {
            if(!SSL_read_ex(f.ssl,buf,sizeof(buf),&n) || !n) goto out;
        } else {
            ssize_t r=recv(f.fd,buf,sizeof(buf),0);
            if(r<=0) goto out;
            n=(size_t)r;
        }
        if(nghttp2_session_mem_recv2(session,buf,n)!=(nghttp2_ssize)n) goto out;
    }
    if(!f.complete || f.pos!=f.length || f.requests!=1) goto out;
    /* Diagnostic neuf : fermeture progressive après GOAWAY. Sur TLS,
     * transmettre close_notify puis lire les dernières trames du pair
     * jusqu'à son close_notify ; achever ensuite la fermeture. */
    unsigned drained=0;
    if(f.ssl) {
        int closing=SSL_shutdown(f.ssl);
        if(closing<0) goto out;
        for(;closing==0 && drained<128;drained++) {
            uint8_t buf[4096];size_t n=0;
            if(SSL_read_ex(f.ssl,buf,sizeof(buf),&n)) {
                if(!n || nghttp2_session_mem_recv2(session,buf,n)!=(nghttp2_ssize)n) goto out;
                continue;
            }
            if(SSL_get_error(f.ssl,0)!=SSL_ERROR_ZERO_RETURN) goto out;
            break;
        }
        if(drained==128 || (closing==0 && SSL_shutdown(f.ssl)!=1)) goto out;
    }
    if(shutdown(f.fd,SHUT_WR)) goto out;
    for(unsigned i=0;i<128;i++) {
        uint8_t buf[4096];ssize_t n=recv(f.fd,buf,sizeof(buf),0);
        if(n==0) {rc=0;break;}
        if(n<0) goto out;
        if(!f.ssl && nghttp2_session_mem_recv2(session,buf,(size_t)n)!=n) goto out;
        drained++;
    }
    if(!rc) fprintf(stderr,"fixture %s : GOAWAY + FIN + drainage %u, flux complet\n",tls?"TLS":"h2c",drained);
out:
    if(rc) {perror("fixture H2");ERR_print_errors_fp(stderr);}
    if(session) nghttp2_session_del(session);
    if(cb) nghttp2_session_callbacks_del(cb);
    if(f.ssl) SSL_free(f.ssl);
    if(f.fd>=0) close(f.fd);
    if(ctx) SSL_CTX_free(ctx);
    return rc;
}
struct received {char data[128];size_t len;};
static size_t receive(char *p,size_t size,size_t count,void *arg)
{
    struct received *r=arg;size_t n=size*count;
    if(n>sizeof(r->data)-r->len) return 0;
    memcpy(r->data+r->len,p,n);r->len+=n;return n;
}
static int request(int tls,const char *cert,const char *pin,int provider)
{
    CURL *easy=curl_easy_init();
    CURLM *multi=NULL;
    int attached=0;
    if(!easy) return 1;
    char url[128];struct received r={0};
    int n=snprintf(url,sizeof(url),"%s://127.0.0.1:%u/h2",tls?"https":"http",ntohs(port));
    int rc=1;
#define OPT(k,v) do { if(curl_easy_setopt(easy,k,v)!=CURLE_OK) goto out; } while(0)
    if(n<=0 || (size_t)n>=sizeof(url)) goto out;
    OPT(CURLOPT_URL,url);OPT(CURLOPT_NOPROXY,"*");
    OPT(CURLOPT_PROTOCOLS_STR,tls?"https":"http");OPT(CURLOPT_FOLLOWLOCATION,0L);
    OPT(CURLOPT_TIMEOUT_MS,5000L);OPT(CURLOPT_CONNECTTIMEOUT_MS,1500L);
    OPT(CURLOPT_NOSIGNAL,1L);OPT(CURLOPT_ACCEPT_ENCODING,"br");
    OPT(CURLOPT_WRITEFUNCTION,receive);OPT(CURLOPT_WRITEDATA,&r);
    OPT(CURLOPT_HTTP_VERSION,tls?CURL_HTTP_VERSION_2TLS:CURL_HTTP_VERSION_2_PRIOR_KNOWLEDGE);
    if(tls) {
        OPT(CURLOPT_CAINFO,cert);OPT(CURLOPT_SSL_VERIFYPEER,1L);OPT(CURLOPT_SSL_VERIFYHOST,2L);
        OPT(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_3);
    }
    CURLcode code=CURLE_FAILED_INIT;
    if(provider) {
        /* Ordinary validated TLS with a connection-owned built-in provider.
           The easy handle is destroyed before the multi/connection pool. */
        OPT(CURLOPT_SSLENGINE,"default");
        OPT(CURLOPT_PINNEDPUBLICKEY,pin);
        multi=curl_multi_init();
        if(!multi || curl_multi_add_handle(multi,easy)!=CURLM_OK) goto out;
        attached=1;
        int running=0;
        do {
            if(curl_multi_perform(multi,&running)!=CURLM_OK) goto out;
            if(running && curl_multi_poll(multi,NULL,0,500,NULL)!=CURLM_OK) goto out;
        } while(running);
        int queued=0;
        CURLMsg *message;
        while((message=curl_multi_info_read(multi,&queued))) {
            if(message->msg==CURLMSG_DONE && message->easy_handle==easy)
                code=message->data.result;
        }
    } else code=curl_easy_perform(easy);
    if(code!=CURLE_OK) {fprintf(stderr,"curl %s : %s\n",tls?"TLS":"h2c",curl_easy_strerror(code));goto out;}
    long status=0,version=0,verify=-1;
    if(curl_easy_getinfo(easy,CURLINFO_RESPONSE_CODE,&status) || status!=200 ||
       curl_easy_getinfo(easy,CURLINFO_HTTP_VERSION,&version) || version!=CURL_HTTP_VERSION_2_0 ||
       r.len!=sizeof(payload)-1 || memcmp(r.data,payload,r.len)) goto out;
    if(tls && (curl_easy_getinfo(easy,CURLINFO_SSL_VERIFYRESULT,&verify) || verify!=0)) goto out;
    printf("curl %s : HTTP/2 200 Brotli, %zu octets exacts, vérification=%ld\n",
           provider?"TLS provider + pin + multi":tls?"TLS":"h2c",r.len,verify);
    rc=0;
out:
    if(attached && curl_multi_remove_handle(multi,easy)!=CURLM_OK) rc=1;
    curl_easy_cleanup(easy);
    if(multi && curl_multi_cleanup(multi)!=CURLM_OK) rc=1;
    return rc;
#undef OPT
}
int main(int argc,char **argv)
{
    if(argc<4) return 1;
    int provider=!strcmp(argv[1],"tls-provider");
    int tls=provider || !strcmp(argv[1],"tls");
    if((provider && argc!=5) || (!provider && argc!=4) ||
       (!tls && strcmp(argv[1],"h2c"))) return 1;
    signal(SIGPIPE,SIG_IGN);
    int listener=listener_local();
    if(listener<0) return 1;
    pid_t parent=getpid(),child=fork();
    if(child<0) {close(listener);return 1;}
    if(!child) {
        if(prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(2);
        int rc=serve(listener,tls,argv[2],argv[3]);
        close(listener);_exit(rc);
    }
    close(listener);
    int rc=1;
    if(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK) {
        rc=request(tls,argv[2],provider?argv[4]:NULL,provider);curl_global_cleanup();
    }
    if(rc) kill(child,SIGTERM);
    int status;
    if(waitpid(child,&status,0)!=child || !WIFEXITED(status) || WEXITSTATUS(status)) return 1;
    return rc;
}
