/* SPDX-License-Identifier: MIT */
/* Test générique de l'API v2 et des refus explicites sans réseau. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <nfsc/libnfs.h>
#include <nfsc/libnfs-raw.h>

#ifndef LIBNFS_API_V2
#error API v2 requise
#endif
#ifndef LIBNFS_FEATURE_NFS4_2
#error API NFSv4.2 requise
#endif

static int (*volatile read_at)(struct nfs_context *, struct nfsfh *, void *, size_t, uint64_t) = nfs_pread;
static struct rpc_pdu *(*volatile read_rpc)(struct rpc_context *, rpc_cb, void *, size_t, struct READ3args *, void *) = rpc_nfs3_read_task;
static struct rpc_pdu *(*volatile compound_rpc)(struct rpc_context *, rpc_cb, struct COMPOUND4args *, void *) = rpc_nfs4_compound_task;

static int callbacks;
static void unexpected(struct rpc_context *rpc, int status, void *data, void *opaque)
{
    (void)rpc; (void)status; (void)data; (void)opaque; ++callbacks;
}

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "libnfs : %s (%s)\n", #e, nfs_get_error(nfs)); nfs_destroy_context(nfs); return 1; } } while (0)
int main(void)
{
    struct nfs_context *nfs=nfs_init_context();
    if (!nfs) return 1;
    CHECK(read_at && read_rpc && compound_rpc);
    CHECK(!nfs_set_version(nfs,3) && nfs_get_version(nfs)==3);
    CHECK(!nfs_set_version(nfs,4) && nfs_get_version(nfs)==4);
    CHECK(!nfs_set_version(nfs,NFS_V4_2) && nfs_get_version(nfs)==NFS_V4_2);
    CHECK(nfs_set_version(nfs,5)<0 && nfs_get_version(nfs)==NFS_V4_2);
    struct nfs_url *url=nfs_parse_url_full(nfs,"nfs://127.0.0.1/export/file?version=4.2&xprtsec=none");
    CHECK(url && !strcmp(url->server,"127.0.0.1") && !strcmp(url->path,"/export") &&
          !strcmp(url->file,"/file") && nfs_get_version(nfs)==NFS_V4_2);
    nfs_destroy_url(url);
    CHECK(!nfs_parse_url_full(nfs,"nfs://127.0.0.1/export/file?version=4.1") &&
          strstr(nfs_get_error(nfs),"not supported"));
    CHECK(!nfs_parse_url_full(nfs,"nfs://127.0.0.1/export/file?xprtsec=tls") &&
          strstr(nfs_get_error(nfs),"RPC-with-TLS unavailable"));
    CHECK(!nfs_parse_url_full(nfs,"nfs://127.0.0.1/export/file?xprtsec=mtls") &&
          strstr(nfs_get_error(nfs),"RPC-with-TLS unavailable"));
    CHECK(!nfs_parse_url_full(nfs,"nfs://127.0.0.1/export/file?xprtsec=invalid") &&
          strstr(nfs_get_error(nfs),"refused"));
    CHECK(!nfs_parse_url_full(nfs,"nfs://127.0.0.1/export/file?sec=krb5p") &&
          strstr(nfs_get_error(nfs),"Unknown url argument"));
    struct rpc_context *rpc=nfs_get_rpc_context(nfs);
    nfs_set_security(nfs,RPC_SEC_KRB5P);
    CHECK(strstr(nfs_get_error(nfs),"Kerberos/GSSAPI unavailable"));
    CHECK(nfs_mount(nfs,"127.0.0.1","/fixture")<0 && rpc_get_fd(rpc)==-1 &&
          strstr(nfs_get_error(nfs),"Kerberos/GSSAPI unavailable"));
    CHECK(rpc_connect_async(rpc,"127.0.0.1",1,unexpected,NULL)<0 &&
          rpc_get_fd(rpc)==-1 && !callbacks);
    CHECK(!rpc_nfs3_null_task(rpc,unexpected,NULL) && !callbacks &&
          rpc_get_fd(rpc)==-1);
    nfs_set_security(nfs,RPC_SEC_UNDEFINED);
    nfs_destroy_context(nfs);
    puts("libnfs API v2 : NFSv3/v4.0/v4.2 explicites, URL, TLS/mTLS et Kerberos refusés sans downgrade");
    return 0;
}
