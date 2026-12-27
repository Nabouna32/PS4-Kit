/* SPDX-License-Identifier: MIT */
/* RPC NFS synthétique : boucle locale, sans export de fichiers. */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <nfsc/libnfs.h>
#include <nfsc/libnfs-raw.h>
#include <nfsc/libnfs-raw-nfs.h>
#include <nfsc/libnfs-raw-nfs4.h>

static uint16_t port;
static int denied_source_bind, connections, fail_fd;
int __real_bind(int, const struct sockaddr *, socklen_t);
int __real_connect(int, const struct sockaddr *, socklen_t);
int __real_fcntl(int, int, ...);
int __wrap_bind(int fd, const struct sockaddr *addr, socklen_t len)
{
    if (len!=sizeof(struct sockaddr_in) || addr->sa_family!=AF_INET ||
        ((const struct sockaddr_in *)addr)->sin_port ||
        ((const struct sockaddr_in *)addr)->sin_addr.s_addr!=htonl(INADDR_LOOPBACK)) {
        ++denied_source_bind; errno=EACCES; return -1;
    }
    return __real_bind(fd,addr,len);
}
int __wrap_connect(int fd, const struct sockaddr *addr, socklen_t len)
{
    if (len!=sizeof(struct sockaddr_in) || addr->sa_family!=AF_INET || !port ||
        ((const struct sockaddr_in *)addr)->sin_port!=port ||
        ((const struct sockaddr_in *)addr)->sin_addr.s_addr!=htonl(INADDR_LOOPBACK)) {
        errno=EACCES; return -1;
    }
    ++connections;
    return __real_connect(fd,addr,len);
}
#include <stdarg.h>
int __wrap_fcntl(int fd,int cmd,...)
{
    if (fail_fd && cmd==F_GETFL) { errno=EINVAL; return -1; }
    if (cmd==F_GETFD || cmd==F_GETFL) return __real_fcntl(fd,cmd);
    va_list ap;
    va_start(ap,cmd);
    int param=va_arg(ap,int);
    va_end(ap);
    return __real_fcntl(fd,cmd,param);
}
static char content[]="0123456789abcdef";
static int null_proc(struct rpc_context *rpc,struct rpc_msg *call,void *opaque)
{
    (void)opaque;
    return rpc_send_reply(rpc,call,NULL,(zdrproc_t)zdr_void,0);
}
static int read3(struct rpc_context *rpc,struct rpc_msg *call,void *opaque)
{
    (void)opaque;
    READ3args *arg=call->body.cbody.args;
    READ3res res={0};
    res.status=NFS3_OK;
    if (arg->file.data.data_len!=4 || memcmp(arg->file.data.data_val,"file",4)) {
        res.status=NFS3ERR_ACCES;
    } else {
        READ3resok *ok=&res.READ3res_u.resok;
        ok->eof=1;
        if (arg->offset<16) {
            uint32_t n=16-(uint32_t)arg->offset;
            if (n>arg->count) n=arg->count;
            ok->count=n; ok->data.data_len=n; ok->data.data_val=content+arg->offset;
            ok->eof=(arg->offset+n)==16;
        }
    }
    return rpc_send_reply(rpc,call,&res,(zdrproc_t)zdr_READ3res,128);
}
static int compound4(struct rpc_context *rpc,struct rpc_msg *call,void *opaque)
{
    (void)opaque;
    COMPOUND4args *arg=call->body.cbody.args;
    COMPOUND4res res={0};
    nfs_resop4 op[2]={0};
    if (arg->argarray.argarray_len!=2 ||
        arg->argarray.argarray_val[0].argop!=OP_PUTROOTFH ||
        arg->argarray.argarray_val[1].argop!=OP_GETFH) return -1;
    res.tag=arg->tag;
    res.resarray.resarray_val=op;
    op[0].resop=OP_PUTROOTFH;
    if (arg->minorversion==0) {
        res.status=NFS4_OK; res.resarray.resarray_len=2;
        op[0].nfs_resop4_u.opputrootfh.status=NFS4_OK;
        op[1].resop=OP_GETFH; op[1].nfs_resop4_u.opgetfh.status=NFS4_OK;
        op[1].nfs_resop4_u.opgetfh.GETFH4res_u.resok4.object.nfs_fh4_len=4;
        op[1].nfs_resop4_u.opgetfh.GETFH4res_u.resok4.object.nfs_fh4_val="root";
    } else if (arg->minorversion==2) {
        /* No session exists in this minimal fixture. No success is invented. */
        res.status=NFS4ERR_OP_NOT_IN_SESSION; res.resarray.resarray_len=1;
        op[0].nfs_resop4_u.opputrootfh.status=NFS4ERR_OP_NOT_IN_SESSION;
    } else return -1;
    return rpc_send_reply(rpc,call,&res,(zdrproc_t)zdr_COMPOUND4res,128);
}
static int serve(int listener)
{
    int fd=accept4(listener,NULL,NULL,SOCK_NONBLOCK|SOCK_CLOEXEC);
    close(listener);
    if (fd<0) return 1;
    struct rpc_context *rpc=rpc_init_server_context(fd);
    if (!rpc) { close(fd); return 1; }
    struct service_proc v3[]={{NFS3_NULL,null_proc,(zdrproc_t)zdr_void,0,NULL},{NFS3_READ,read3,(zdrproc_t)zdr_READ3args,sizeof(READ3args),NULL}};
    struct service_proc v4[]={{NFSPROC4_NULL,null_proc,(zdrproc_t)zdr_void,0,NULL},{NFSPROC4_COMPOUND,compound4,(zdrproc_t)zdr_COMPOUND4args,sizeof(COMPOUND4args),NULL}};
    if (rpc_register_service(rpc,NFS_PROGRAM,3,v3,2) || rpc_register_service(rpc,NFS4_PROGRAM,4,v4,2)) return 1;
    for (;;) {
        struct pollfd pfd={rpc_get_fd(rpc),(short)rpc_which_events(rpc),0};
        if (poll(&pfd,1,100)<0 || rpc_service(rpc,pfd.revents)<0) break;
    }
    rpc_destroy_context(rpc);
    return 0;
}
struct result {
    int done,status,protocol;
    uint32_t count,eof;
};
static void connected(struct rpc_context *rpc,int status,void *data,void *opaque)
{
    (void)rpc; (void)data;
    struct result *r=opaque; r->done=1; r->status=status;
}
static void got_read(struct rpc_context *rpc,int status,void *data,void *opaque)
{
    connected(rpc,status,data,opaque);
    if (status==RPC_STATUS_SUCCESS && data) {
        struct result *r=opaque;
        READ3res *res=data;
        r->protocol=res->status;
        if (res->status==NFS3_OK) {
            r->count=res->READ3res_u.resok.count; r->eof=res->READ3res_u.resok.eof;
        }
    }
}
static void got_compound(struct rpc_context *rpc,int status,void *data,void *opaque)
{
    connected(rpc,status,data,opaque);
    if (status==RPC_STATUS_SUCCESS && data) {
        struct result *r=opaque;
        COMPOUND4res *res=data;
        r->protocol=res->status; r->count=res->resarray.resarray_len;
        if (res->status==NFS4_OK && r->count==2) {
            nfs_fh4 *fh=&res->resarray.resarray_val[1].nfs_resop4_u.opgetfh.GETFH4res_u.resok4.object;
            r->eof=fh->nfs_fh4_len==4 && !memcmp(fh->nfs_fh4_val,"root",4);
        }
    }
}
static int wait_result(struct rpc_context *rpc,struct result *r)
{
    for (int i=0;!r->done && i<100;++i) {
        struct pollfd pfd={rpc_get_fd(rpc),(short)rpc_which_events(rpc),0};
        if (poll(&pfd,1,50)<0 || rpc_service(rpc,pfd.revents)<0) return -1;
    }
    return r->done && r->status==RPC_STATUS_SUCCESS ? 0 : -1;
}
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"NFS fixture : %s (%s)\n",#e,rpc_get_error(rpc)); goto out; } } while (0)
static int client(void)
{
    int rc=1;
    struct nfs_context *ctx=nfs_init_context();
    if (!ctx) return 1;
    struct rpc_context *rpc=nfs_get_rpc_context(ctx);
    rpc_set_auth(rpc,libnfs_authnone_create());
    rpc_set_timeout(rpc,1000);
    struct result r={0};
    fail_fd=1;
    CHECK(rpc_connect_async(rpc,"127.0.0.1",ntohs(port),connected,&r)<0 &&
          rpc_get_fd(rpc)==-1 && !r.done && connections==0 && strstr(rpc_get_error(rpc),"descriptor flags unavailable"));
    fail_fd=0;
    CHECK(!rpc_connect_port_async(rpc,"127.0.0.1",ntohs(port),NFS_PROGRAM,3,connected,&r));
    CHECK(!wait_result(rpc,&r) && connections==1 && denied_source_bind>0);
    int fd=rpc_get_fd(rpc);
    CHECK((fcntl(fd,F_GETFD)&FD_CLOEXEC)!=0 && (fcntl(fd,F_GETFL)&O_NONBLOCK)!=0);
    uint8_t bytes[10];
    READ3args args={0};
    args.file.data.data_len=4; args.file.data.data_val="file"; args.count=8;
    memset(bytes,0xa5,sizeof(bytes)); r=(struct result){0};
    CHECK(rpc_nfs3_read_task(rpc,got_read,bytes+1,8,&args,&r));
    CHECK(!wait_result(rpc,&r) && r.protocol==NFS3_OK && r.count==8 && !r.eof &&
          !memcmp(bytes+1,"01234567",8) && bytes[0]==0xa5 && bytes[9]==0xa5);
    args.offset=12; memset(bytes,0xa5,sizeof(bytes)); r=(struct result){0};
    CHECK(rpc_nfs3_read_task(rpc,got_read,bytes+1,8,&args,&r));
    CHECK(!wait_result(rpc,&r) && r.protocol==NFS3_OK && r.count==4 && r.eof &&
          !memcmp(bytes+1,"cdef",4) && bytes[0]==0xa5 && bytes[5]==0xa5 && bytes[9]==0xa5);
    args.offset=16; r=(struct result){0};
    CHECK(rpc_nfs3_read_task(rpc,got_read,bytes+1,8,&args,&r));
    CHECK(!wait_result(rpc,&r) && r.protocol==NFS3_OK && r.count==0 && r.eof);
    args.file.data.data_val="deny"; r=(struct result){0};
    CHECK(rpc_nfs3_read_task(rpc,got_read,bytes+1,8,&args,&r));
    CHECK(!wait_result(rpc,&r) && r.protocol==NFS3ERR_ACCES);
    COMPOUND4args compound={0};
    nfs_argop4 ops[2]={0}; ops[0].argop=OP_PUTROOTFH; ops[1].argop=OP_GETFH;
    compound.argarray.argarray_len=2; compound.argarray.argarray_val=ops;
    r=(struct result){0};
    CHECK(rpc_nfs4_compound_task(rpc,got_compound,&compound,&r));
    CHECK(!wait_result(rpc,&r) && r.protocol==NFS4_OK && r.count==2 && r.eof);
    CHECK(!nfs_set_version(ctx,NFS_V4_2));
    compound.minorversion=2; r=(struct result){0};
    CHECK(rpc_nfs4_compound_task(rpc,got_compound,&compound,&r));
    CHECK(!wait_result(rpc,&r) && r.protocol==NFS4ERR_OP_NOT_IN_SESSION && r.count==1);
    rc=0;
out:
    nfs_destroy_context(ctx);
    return rc;
}
int main(void)
{
    int fd=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    socklen_t len=sizeof(addr);
    if (fd<0 || bind(fd,(struct sockaddr *)&addr,len) || listen(fd,1) ||
        getsockname(fd,(struct sockaddr *)&addr,&len) || addr.sin_addr.s_addr!=htonl(INADDR_LOOPBACK) || !addr.sin_port) return 1;
    port=addr.sin_port;
    pid_t parent=getpid(),child=fork();
    if (child<0) return 1;
    if (!child) {
        if (prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(2);
        _exit(serve(fd));
    }
    close(fd);
    int rc=client(),status;
    kill(child,SIGTERM);
    if (waitpid(child,&status,0)!=child) return 1;
    if (!rc) puts("NFS RPC : FD refusé sans connect, lecture v3/seek/EOF/accès refusé, COMPOUND v4.0, v4.2 sans session refusé");
    return rc;
}
