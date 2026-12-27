/* SPDX-License-Identifier: MIT */
/* Deux sessions HTTP/2 en mémoire, aucun réseau. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <nghttp2/nghttp2.h>

struct observation {
    unsigned requests,statuses,closed;
    size_t sizes[2];
    uint8_t bytes[2][32];
};
static int equal(const uint8_t *p,size_t n,const char *str)
{
    return n==strlen(str) && !memcmp(p,str,n);
}
static int header(nghttp2_session *s,const nghttp2_frame *f,
                  const uint8_t *n,size_t nl,const uint8_t *v,size_t vl,
                  uint8_t flags,void *arg)
{
    (void)s; (void)f; (void)flags;
    struct observation *o=(struct observation *)arg;
    if (equal(n,nl,":path") && equal(v,vl,"/fixture")) ++o->requests;
    if (equal(n,nl,":status") && equal(v,vl,"200")) ++o->statuses;
    return 0;
}
static int data_chunk(nghttp2_session *s,uint8_t flags,int32_t id,
                      const uint8_t *p,size_t n,void *arg)
{
    (void)s; (void)flags;
    struct observation *o=(struct observation *)arg;
    if (id!=1 && id!=3) return NGHTTP2_ERR_CALLBACK_FAILURE;
    size_t i=(size_t)(id/2);
    if (n>sizeof(o->bytes[i])-o->sizes[i]) return NGHTTP2_ERR_CALLBACK_FAILURE;
    memcpy(o->bytes[i]+o->sizes[i],p,n); o->sizes[i]+=n;
    return 0;
}
static int closed(nghttp2_session *s,int32_t id,uint32_t error,void *arg)
{
    (void)s;
    struct observation *o=(struct observation *)arg;
    if ((id!=1 && id!=3) || error!=NGHTTP2_NO_ERROR) return NGHTTP2_ERR_CALLBACK_FAILURE;
    ++o->closed;
    return 0;
}
struct payload { const char *text; size_t pos; };
static nghttp2_ssize read_data(nghttp2_session *s,int32_t id,uint8_t *dst,size_t cap,
                              uint32_t *flags,nghttp2_data_source *src,void *user)
{
    (void)s; (void)id; (void)user;
    struct payload *p=(struct payload *)src->ptr;
    size_t n=strlen(p->text)-p->pos;
    if (n>cap) n=cap;
    memcpy(dst,p->text+p->pos,n); p->pos+=n;
    if (p->pos==strlen(p->text)) *flags|=NGHTTP2_DATA_FLAG_EOF;
    return (nghttp2_ssize)n;
}
static nghttp2_nv nv(const char *n,const char *v)
{
    nghttp2_nv h={(uint8_t *)n,(uint8_t *)v,strlen(n),strlen(v),NGHTTP2_NV_FLAG_NONE};
    return h;
}
static int transfer(nghttp2_session *from,nghttp2_session *to)
{
    for (unsigned i=0;i<100;++i) {
        const uint8_t *p=NULL;
        nghttp2_ssize n=nghttp2_session_mem_send2(from,&p);
        if (n<0) return -1;
        if (!n) return 0;
        /* Segmenter un flux valide en petits morceaux, comme un transport ordinaire. */
        while (n>0) {
            size_t k=n>17?17:(size_t)n;
            nghttp2_ssize got=nghttp2_session_mem_recv2(to,p,k);
            if (got!=(nghttp2_ssize)k) return -1;
            p+=k; n-=(nghttp2_ssize)k;
        }
    }
    return -1;
}
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"nghttp2 : %s\n",#e); rc=1; goto done; } } while (0)
int main(void)
{
    int rc=0;
    nghttp2_session_callbacks *cb=NULL;
    nghttp2_session *client=NULL,*server=NULL;
    struct observation c,s;
    memset(&c,0,sizeof(c)); memset(&s,0,sizeof(s));
    struct payload a={"fixture-alpha",0},b={"fixture-beta",0};
    nghttp2_data_provider2 pa,pb;
    nghttp2_nv req[]={nv(":method","GET"),nv(":scheme","https"),nv(":authority","fixture.invalid"),
                      nv(":path","/fixture"),nv("accept","application/octet-stream")};
    nghttp2_nv resp[]={nv(":status","200"),nv("content-type","application/octet-stream")};
    nghttp2_settings_entry setting={NGHTTP2_SETTINGS_MAX_CONCURRENT_STREAMS,16};
    const nghttp2_info *info=nghttp2_version(0);
    CHECK(info && !strcmp(info->version_str,"1.72.0") && info->version_num==NGHTTP2_VERSION_NUM);
    CHECK(!nghttp2_session_callbacks_new(&cb));
    nghttp2_session_callbacks_set_on_header_callback(cb,header);
    nghttp2_session_callbacks_set_on_data_chunk_recv_callback(cb,data_chunk);
    nghttp2_session_callbacks_set_on_stream_close_callback(cb,closed);
    CHECK(!nghttp2_session_client_new(&client,cb,&c) && !nghttp2_session_server_new(&server,cb,&s));
    CHECK(!nghttp2_submit_settings(client,NGHTTP2_FLAG_NONE,&setting,1));
    CHECK(!nghttp2_submit_settings(server,NGHTTP2_FLAG_NONE,&setting,1));
    CHECK(!transfer(client,server) && !transfer(server,client) && !transfer(client,server));
    CHECK(nghttp2_session_get_remote_settings(client,NGHTTP2_SETTINGS_MAX_CONCURRENT_STREAMS)==16);
    CHECK(nghttp2_submit_request2(client,NULL,req,5,NULL,NULL)==1);
    CHECK(nghttp2_submit_request2(client,NULL,req,5,NULL,NULL)==3);
    CHECK(!transfer(client,server) && s.requests==2);
    pa.source.ptr=&a; pa.read_callback=read_data;
    pb.source.ptr=&b; pb.read_callback=read_data;
    CHECK(!nghttp2_submit_response2(server,1,resp,2,&pa));
    CHECK(!nghttp2_submit_response2(server,3,resp,2,&pb));
    CHECK(!transfer(server,client) && !transfer(client,server));
    CHECK(c.statuses==2 && c.sizes[0]==strlen(a.text) && c.sizes[1]==strlen(b.text));
    CHECK(!memcmp(c.bytes[0],a.text,c.sizes[0]) && !memcmp(c.bytes[1],b.text,c.sizes[1]));
    CHECK(c.closed==2 && s.closed==2);
    CHECK(!nghttp2_submit_goaway(client,NGHTTP2_FLAG_NONE,0,NGHTTP2_NO_ERROR,NULL,0));
    CHECK(!nghttp2_submit_goaway(server,NGHTTP2_FLAG_NONE,3,NGHTTP2_NO_ERROR,NULL,0));
    CHECK(!transfer(client,server) && !transfer(server,client));
done:
    if (client) nghttp2_session_del(client);
    if (server) nghttp2_session_del(server);
    if (cb) nghttp2_session_callbacks_del(cb);
    if (!rc) puts("nghttp2 1.72.0 : deux requêtes/réponses HTTP/2 en mémoire, DATA et fermeture correctes");
    return rc;
}
