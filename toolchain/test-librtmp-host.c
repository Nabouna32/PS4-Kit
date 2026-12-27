/* SPDX-License-Identifier: MIT */
/* Témoin client positif RTMP/RTMPS : serveur synthétique éphémère,
 * transport strictement local, aucun média tiers ni extension propriétaire. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include <openssl/ssl.h>
#include <openssl/rand.h>
#include <librtmp/rtmp.h>
static uint16_t port;
static const unsigned char message[]={2,0,10,'o','n','M','e','t','a','D','a','t','a',2,0,7,'P','S','4',' ','K','i','t'};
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
    if(!loopback(addr,len,0)){errno=EACCES;return -1;}
    return __real_bind(fd,addr,len);
}
int __wrap_connect(int fd,const struct sockaddr *addr,socklen_t len)
{
    if(!loopback(addr,len,port)){errno=EACCES;return -1;}
    return __real_connect(fd,addr,len);
}
static int listen_local(void)
{
    int fd=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    socklen_t len=sizeof(addr);
    if(fd<0 || bind(fd,(struct sockaddr *)&addr,len) || listen(fd,1) ||
       getsockname(fd,(struct sockaddr *)&addr,&len) ||
       addr.sin_addr.s_addr!=htonl(INADDR_LOOPBACK) || !addr.sin_port) {
        if(fd>=0)close(fd);
        return -1;
    }
    port=addr.sin_port;return fd;
}
struct peer {int fd;SSL *ssl;};
static int read_all(struct peer *p,unsigned char *data,size_t n)
{
    while(n) {
        size_t got=0;
        if(p->ssl) {if(!SSL_read_ex(p->ssl,data,n,&got)||!got)return -1;}
        else {ssize_t r=recv(p->fd,data,n,0);if(r<=0)return -1;got=(size_t)r;}
        data+=got;n-=got;
    }
    return 0;
}
static int write_all(struct peer *p,const unsigned char *data,size_t n)
{
    while(n) {
        size_t got=0;
        if(p->ssl) {if(!SSL_write_ex(p->ssl,data,n,&got)||!got)return -1;}
        else {ssize_t r=send(p->fd,data,n,MSG_NOSIGNAL);if(r<=0)return -1;got=(size_t)r;}
        data+=got;n-=got;
    }
    return 0;
}
static int serve(int listener,int tls,const char *cert,const char *key)
{
    int rc=1;SSL_CTX *ctx=NULL;struct peer p={.fd=-1};
    struct timeval timeout={.tv_sec=3};
    p.fd=accept4(listener,NULL,NULL,SOCK_CLOEXEC);
    if(p.fd<0 || setsockopt(p.fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout)) ||
       setsockopt(p.fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout))) goto end;
    if(tls) {
        ctx=SSL_CTX_new(TLS_server_method());
        if(!ctx || SSL_CTX_set_min_proto_version(ctx,TLS1_2_VERSION)!=1 ||
           SSL_CTX_use_certificate_file(ctx,cert,SSL_FILETYPE_PEM)!=1 ||
           SSL_CTX_use_PrivateKey_file(ctx,key,SSL_FILETYPE_PEM)!=1) goto end;
        p.ssl=SSL_new(ctx);
        if(!p.ssl || SSL_set_fd(p.ssl,p.fd)!=1 || SSL_accept(p.ssl)!=1) goto end;
    }
    unsigned char c1[1537],s1[1537]={3},c2[1536];
    if(read_all(&p,c1,sizeof(c1)) || c1[0]!=3 || RAND_bytes(s1+9,1528)!=1 ||
       write_all(&p,s1,sizeof(s1)) || read_all(&p,c2,sizeof(c2)) ||
       memcmp(s1+1,c2,1536) || write_all(&p,c1+1,1536)) goto end;
    unsigned char hdr[12],invoke[4096];
    if(read_all(&p,hdr,sizeof(hdr)) || hdr[0]!=3 || hdr[7]!=0x14) goto end;
    size_t body=((size_t)hdr[4]<<16)|((size_t)hdr[5]<<8)|hdr[6];
    if(body<10 || body>sizeof(invoke)) goto end;
    for(size_t offset=0;offset<body;) {
        if(offset) {
            unsigned char continuation;
            if(read_all(&p,&continuation,1) || continuation!=0xc3) goto end;
        }
        size_t chunk=body-offset;if(chunk>128)chunk=128;
        if(read_all(&p,invoke+offset,chunk))goto end;
        offset+=chunk;
    }
    if(invoke[0]!=2 || invoke[1]!=0 || invoke[2]!=7 || memcmp(invoke+3,"connect",7))goto end;
    /* Message AMF0 Info valide, pas une piste musicale ni un accès protégé. */
    unsigned char packet[12+sizeof(message)]={4,0,0,0,0,0,sizeof(message),0x12,1,0,0,0};
    memcpy(packet+12,message,sizeof(message));
    if(write_all(&p,packet,sizeof(packet)))goto end;
    if(p.ssl) {
        int closed=SSL_shutdown(p.ssl);
        if(closed==0)closed=SSL_shutdown(p.ssl);
        if(closed!=1){fprintf(stderr,"TLS close_notify non confirmé (%d)\n",closed);goto end;}
    }
    if(shutdown(p.fd,SHUT_WR)!=0){perror("fixture FIN");goto end;}
    unsigned char tail;
    if(recv(p.fd,&tail,1,0)!=0){perror("fixture drainage");goto end;}
    fprintf(stderr,"fixture %s : handshake, connect AMF, metadata, fermeture OK\n",tls?"RTMPS":"RTMP");
    rc=0;
end:
    if(rc)fprintf(stderr,"fixture %s : échec\n",tls?"RTMPS":"RTMP");
    if(p.ssl)SSL_free(p.ssl);
    if(ctx)SSL_CTX_free(ctx);
    if(p.fd>=0)close(p.fd);
    return rc;
}
static int request(int tls,const char *cert)
{
    char url[128];
    int n=snprintf(url,sizeof(url),"%s://127.0.0.1:%u/fixture/stream",tls?"rtmps":"rtmp",ntohs(port));
    if(n<=0 || (size_t)n>=sizeof(url))return 1;
    if(tls && setenv("LIBRTMP_CA_FILE",cert,1))return 1;
    RTMP *r=RTMP_Alloc();
    if(!r)return 1;
    RTMP_Init(r);
    int rc=1;
    RTMPPacket packet={0};
    if(RTMP_LibVersion()!=RTMP_LIB_VERSION || !RTMP_SetupURL(r,url))goto end;
    r->Link.timeout=3;
    if(!RTMP_Connect(r,NULL) || !RTMP_IsConnected(r))goto end;
    if(!RTMP_ReadPacket(r,&packet) || !RTMPPacket_IsReady(&packet) ||
       packet.m_packetType!=RTMP_PACKET_TYPE_INFO || packet.m_nBodySize!=sizeof(message) ||
       memcmp(packet.m_body,message,sizeof(message)))goto end;
    rc=0;
end:
    RTMPPacket_Free(&packet);
    RTMP_Close(r);
    if(RTMP_IsConnected(r))rc=1;
    RTMP_Free(r);
    if(tls)unsetenv("LIBRTMP_CA_FILE");
    if(!rc)printf("librtmp API 0x%06x : %s, metadata originale %zu octets exacts\n",RTMP_LIB_VERSION,tls?"RTMPS":"RTMP",sizeof(message));
    return rc;
}
int main(int argc,char **argv)
{
    if(argc!=4)return 1;
    int tls=!strcmp(argv[1],"tls");
    if(!tls && strcmp(argv[1],"plain"))return 1;
    signal(SIGPIPE,SIG_IGN);
    int listener=listen_local();
    if(listener<0)return 1;
    pid_t parent=getpid(),child=fork();
    if(child<0){close(listener);return 1;}
    if(!child){
        if(prctl(PR_SET_PDEATHSIG,SIGKILL)||getppid()!=parent)_exit(2);
        int rc=serve(listener,tls,argv[2],argv[3]);close(listener);_exit(rc);
    }
    close(listener);
    int rc=request(tls,argv[2]);
    if(rc)kill(child,SIGTERM);
    int status;
    if(waitpid(child,&status,0)!=child || !WIFEXITED(status) || WEXITSTATUS(status))return 1;
    return rc;
}
