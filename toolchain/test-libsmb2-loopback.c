/* SPDX-License-Identifier: MIT */
/* Test d'intégration hôte : données synthétiques, boucle locale seulement. */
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
#include <time.h>
#include <unistd.h>
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include "libsmb2-private.h"
#include "smb2-signing.h"
#include "smb3-seal.h"

int __real_bind(int, const struct sockaddr *, socklen_t);
int __real_connect(int, const struct sockaddr *, socklen_t);
int __wrap_bind(int fd, const struct sockaddr *addr, socklen_t len)
{
    if (len != sizeof(struct sockaddr_in) || addr->sa_family != AF_INET) {
        errno = EACCES; return -1;
    }
    struct sockaddr_in local;
    memcpy(&local, addr, sizeof(local));
    if (local.sin_addr.s_addr != htonl(INADDR_ANY) &&
        local.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) {
        errno = EACCES; return -1;
    }
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return __real_bind(fd, (const struct sockaddr *)&local, len);
}
int __wrap_connect(int fd, const struct sockaddr *addr, socklen_t len)
{
    if (len != sizeof(struct sockaddr_in) || addr->sa_family != AF_INET ||
        ((const struct sockaddr_in *)addr)->sin_addr.s_addr != htonl(INADDR_LOOPBACK)) {
        errno = EACCES; return -1;
    }
    return __real_connect(fd, addr, len);
}

static int signatures, ciphertext, plaintext;
int __real_smb2_pdu_add_signature(struct smb2_context *, struct smb2_pdu *);
int __real_smb3_encrypt_pdu(struct smb2_context *, struct smb2_pdu *);
int __real_smb3_decrypt_pdu(struct smb2_context *);
int __wrap_smb2_pdu_add_signature(struct smb2_context *ctx, struct smb2_pdu *pdu)
{
    int rc = __real_smb2_pdu_add_signature(ctx, pdu);
    if (!rc && (pdu->header.flags & SMB2_FLAGS_SIGNED)) ++signatures;
    return rc;
}
int __wrap_smb3_encrypt_pdu(struct smb2_context *ctx, struct smb2_pdu *pdu)
{
    int rc = __real_smb3_encrypt_pdu(ctx, pdu);
    if (!rc && pdu->crypt && pdu->crypt_len > 52 &&
        !memcmp(pdu->crypt, "\xfdSMB", 4)) ++ciphertext;
    return rc;
}
int __wrap_smb3_decrypt_pdu(struct smb2_context *ctx)
{
    int rc = __real_smb3_decrypt_pdu(ctx);
    if (!rc) ++plaintext;
    return rc;
}
static int authorize(struct smb2_server *server, struct smb2_context *ctx,
                     const char *user, const char *domain, const char *workstation)
{
    (void)server; (void)domain; (void)workstation;
    if (!user || strcmp(user, "fixture")) return -1;
    smb2_set_user(ctx, "fixture");
    smb2_set_password(ctx, "synthetic-only");
    return 0;
}
static int tree(struct smb2_server *s, struct smb2_context *ctx,
                struct smb2_tree_connect_request *req, struct smb2_tree_connect_reply *rep)
{
    (void)s; (void)ctx; (void)req;
    rep->share_type = SMB2_SHARE_TYPE_PIPE;
    return 0;
}
static int okay(struct smb2_server *s, struct smb2_context *ctx)
{
    (void)s; (void)ctx; return 0;
}
static int disconnect_tree(struct smb2_server *s, struct smb2_context *ctx, uint32_t id)
{
    (void)id; return okay(s,ctx);
}
/* Serveur srvsvc synthétique : petite réponse NDR32, aucun fichier. */
static int create_pipe(struct smb2_server *s, struct smb2_context *ctx,
                       struct smb2_create_request *req, struct smb2_create_reply *rep)
{
    (void)s; (void)ctx;
    if (!req->name || strcmp(req->name, "srvsvc")) return -1;
    rep->file_id[0] = 7;
    return 0;
}
static int close_pipe(struct smb2_server *s, struct smb2_context *ctx,
                      struct smb2_close_request *req, struct smb2_close_reply *rep)
{
    (void)s; (void)ctx; (void)rep;
    return req->file_id[0] == 7 ? 0 : -1;
}
static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 |
           (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static void put32(uint8_t *p, uint32_t n)
{
    for (unsigned i=0; i<4; ++i) p[i] = (uint8_t)(n>>(8*i));
}
static void word(uint8_t *buf, size_t *len, uint32_t n)
{
    *len = (*len + 3) & ~(size_t)3;
    put32(buf + *len, n); *len += 4;
}
static void str16(uint8_t *buf, size_t *len, const char *s)
{
    uint32_t n = (uint32_t)strlen(s)+1;
    word(buf,len,n); word(buf,len,0); word(buf,len,n);
    for (uint32_t i=0;i<n;++i) {
        buf[(*len)++] = (uint8_t)s[i];
        buf[(*len)++] = 0;
    }
}
static int rpc(struct smb2_server *s, struct smb2_context *ctx,
                struct smb2_ioctl_request *req, struct smb2_ioctl_reply *rep)
{
    (void)s; (void)ctx;
    static uint8_t response[512];
    const uint8_t *p = req->input;
    size_t len;
    if (req->ctl_code != SMB2_FSCTL_PIPE_TRANSCEIVE || req->file_id[0] != 7 ||
        req->input_count < 24 || p[0] != 5 || p[4] != 0x10) return -1;
    memset(response, 0, sizeof(response));
    response[0]=5; response[3]=3; response[4]=0x10;
    memcpy(response+12,p+12,4);
    if (p[2] == 11 && req->input_count == 72) {
        response[2]=12;
        response[17]=128; response[19]=128;
        response[28]=1; /* résultat unique : acceptation */
        memcpy(response+36,p+52,20); /* syntaxe de transfert proposée */
        len=56;
    } else if (p[2] == 0 && p[22] == 15 && p[23] == 0 &&
               req->input_count >= 40) {
        /* Le nom du serveur est une chaîne NDR32 suivie du niveau. */
        uint32_t count=get32(p+36);
        if (!count || count > 100) return -1;
        size_t off=(40+2*(size_t)count+3)&~(size_t)3;
        if (off+8 > req->input_count) return -1;
        uint32_t level=get32(p+off);
        if (level>2 || get32(p+off+4)!=level) return -1;
        response[2]=2; len=24;
        word(response,&len,level); word(response,&len,level);
        word(response,&len,1); /* conteneur non null */
        word(response,&len,1); word(response,&len,2); word(response,&len,1);
        word(response,&len,3); /* nom */
        if (level>0) {
            word(response,&len,SMB2_SHARE_TYPE_DISKTREE); word(response,&len,4);
        }
        if (level==2) {
            word(response,&len,0); word(response,&len,8); word(response,&len,1);
            word(response,&len,5); word(response,&len,0);
        }
        str16(response,&len,"fixture");
        if (level>0) str16(response,&len,"synthetic");
        if (level==2) str16(response,&len,"virtual");
        word(response,&len,1); word(response,&len,0); word(response,&len,0);
        put32(response+16,(uint32_t)(len-24));
    } else return -1;
    response[8]=(uint8_t)len; response[9]=(uint8_t)(len>>8);
    rep->ctl_code=req->ctl_code; memcpy(rep->file_id,req->file_id,SMB2_FD_SIZE);
    rep->output_count=(uint32_t)len; rep->output=response;
    return 0;
}
static int enumerate(struct smb2_context *ctx)
{
    for (int level=0; level<=2; ++level) {
        struct smb2_share_enum_reply *rep=smb2_share_enum_sync(ctx,(enum smb2_share_info_level)level);
        if (!rep) {
            fprintf(stderr,"enum niveau=%d : %s\n",level,smb2_get_error(ctx));
            return -1;
        }
        int valid=rep->level==(unsigned)level && rep->entries_read==1 && rep->total_entries==1;
        if (valid && level==0) valid=!strcmp(rep->share_info.info_0->netname,"fixture");
        if (valid && level==1) {
            struct smb2_share_info_1 *e=rep->share_info.info_1;
            valid=!strcmp(e->netname,"fixture") && !strcmp(e->remark,"synthetic") && e->type==SMB2_SHARE_TYPE_DISKTREE;
        }
        if (valid && level==2) {
            struct smb2_share_info_2 *e=rep->share_info.info_2;
            valid=!strcmp(e->netname,"fixture") && !strcmp(e->remark,"synthetic") &&
                !strcmp(e->path,"virtual") && e->type==SMB2_SHARE_TYPE_DISKTREE &&
                e->max_users==8 && e->current_users==1 && !e->passwd;
        }
        smb2_free_data(ctx,rep);
        if (!valid) return -1;
    }
    puts("srvsvc NetrShareEnum : niveaux 0/1/2, entrées et valeurs synthétiques vérifiées");
    return 0;
}

static int ready_fd;
static void ready(struct smb2_server *s, fd_set *r, fd_set *w, int *max)
{
    (void)r; (void)w; (void)max;
    if (ready_fd < 0) return;
    struct sockaddr_in addr;
    socklen_t n = sizeof(addr);
    if (getsockname(s->fd, (struct sockaddr *)&addr, &n) ||
        n != sizeof(addr) || addr.sin_addr.s_addr != htonl(INADDR_LOOPBACK) ||
        write(ready_fd, &addr.sin_port, sizeof(addr.sin_port)) != sizeof(addr.sin_port))
        _exit(2);
    close(ready_fd); ready_fd = -1;
}
static void new_client(struct smb2_context *ctx, void *unused)
{
    (void)unused;
    smb2_set_version(ctx, SMB2_VERSION_0311);
    smb2_set_authentication(ctx, SMB2_SEC_NTLMSSP);
    smb2_set_timeout(ctx, 3);
}
static int client(const char *server, int seal, int good)
{
    int rc = -1;
    struct smb2_context *ctx = smb2_init_context();
    if (!ctx) return -1;
    smb2_set_version(ctx, SMB2_VERSION_0311);
    smb2_set_authentication(ctx, SMB2_SEC_NTLMSSP);
    smb2_set_user(ctx, "fixture");
    smb2_set_password(ctx, good ? "synthetic-only" : "incorrect-synthetic");
    smb2_set_domain(ctx, "WORKGROUP");
    smb2_set_timeout(ctx, 3);
    smb2_set_sign(ctx, 1);
    smb2_set_seal(ctx, seal);
    smb2_set_security_mode(ctx, SMB2_NEGOTIATE_SIGNING_ENABLED | SMB2_NEGOTIATE_SIGNING_REQUIRED);
    int status = smb2_connect_share(ctx, server, "IPC$", "fixture");
    if (!good) {
        if (status == -ECONNREFUSED && (uint32_t)smb2_get_nterror(ctx) == SMB2_STATUS_LOGON_FAILURE) rc = 0;
    } else if (!status && smb2_get_dialect(ctx) == SMB2_VERSION_0311) {
        signatures = ciphertext = plaintext = 0;
        status = smb2_echo(ctx);
        if (!status && signatures > 0 &&
            (seal ? (ciphertext > 0 && plaintext > 0) : (ciphertext == 0 && plaintext == 0)))
            rc = 0;
        fprintf(stderr, "echo mode=%d status=%d sign=%d encrypt=%d decrypt=%d\n",
                seal, status, signatures, ciphertext, plaintext);
    }
    if (!rc && good && seal) rc=enumerate(ctx);
    if (rc) fprintf(stderr, "client mode=%d expected_auth=%d status=%d : %s\n",
                    seal, good, status, smb2_get_error(ctx));
    smb2_destroy_context(ctx);
    return rc;
}
int main(void)
{
    int pipefd[2];
    if (pipe(pipefd)) return 1;
    pid_t parent = getpid(), child = fork();
    if (child < 0) return 1;
    if (!child) {
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent) _exit(2);
        close(pipefd[0]); ready_fd = pipefd[1];
        struct smb2_server_request_handlers handlers = {
            .authorize_user = authorize, .session_established = okay,
            .tree_connect_cmd = tree, .tree_disconnect_cmd = disconnect_tree,
            .logoff_cmd = okay, .echo_cmd = okay,
            .create_cmd=create_pipe, .close_cmd=close_pipe, .ioctl_cmd=rpc
        };
        struct smb2_server server = {.handlers = &handlers, .signing_enabled = 1,
                                     .allow_anonymous = 0, .extra_fdset = ready};
        strcpy(server.hostname, "fixture");
        int status = smb2_serve_port(&server, 1, new_client, NULL);
        _exit(status ? 2 : 0);
    }
    close(pipefd[1]);
    uint16_t port;
    int rc = 1;
    if (read(pipefd[0], &port, sizeof(port)) == sizeof(port) && port) {
        char addr[32];
        snprintf(addr, sizeof(addr), "127.0.0.1:%u", ntohs(port));
        if (!client(addr, 0, 1) && !client(addr, 1, 1) && !client(addr, 1, 0)) rc = 0;
    }
    close(pipefd[0]);
    kill(child, SIGTERM);
    int status;
    if (waitpid(child, &status, 0) != child) return 1;
    if (!rc) puts("SMB 3.1.1 : NTLMSSP synthétique, signature, seal, mauvais mot de passe refusé");
    return rc;
}
