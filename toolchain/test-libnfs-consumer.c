/* SPDX-License-Identifier: MIT */
/* Consommation ordinaire de l'API, sans connexion ni paquet réseau. */
#include <stdint.h>
#include <stdio.h>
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

int main(void)
{
    struct nfs_context *ctx = nfs_init_context();
    if (!ctx) return 1;
    int valid = read_at && read_rpc && compound_rpc &&
        !nfs_set_version(ctx, 3) && nfs_get_version(ctx) == 3 &&
        !nfs_set_version(ctx, 4) && nfs_get_version(ctx) == 4 &&
        !nfs_set_version(ctx, NFS_V4_2) && nfs_get_version(ctx) == NFS_V4_2;
    struct nfs_url *url = nfs_parse_url_full(ctx, "nfs://127.0.0.1/export/file?version=4.2&xprtsec=none");
    valid = valid && url && !strcmp(url->server, "127.0.0.1") &&
        !strcmp(url->path, "/export") && !strcmp(url->file, "/file") &&
        rpc_get_fd(nfs_get_rpc_context(ctx)) == -1;
    if (url) nfs_destroy_url(url);
    nfs_destroy_context(ctx);
    if (!valid) return 1;
    puts("libnfs : API v2, dialectes 3/4/4.2 et URL explicite, aucun socket ouvert");
    return 0;
}
