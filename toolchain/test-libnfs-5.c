// SPDX-License-Identifier: MIT
// Contrat de construction et de parsing hors connexion, sans montage réel.
#include <assert.h>
#include <sys/time.h>
#include <nfsc/libnfs.h>
#include <string.h>

int main(void)
{
    struct nfs_context *ctx = nfs_init_context();
    assert(ctx);
    assert(nfs_get_fd(ctx) < 0);
    assert(nfs_set_version(ctx, 3) == 0);
    assert(nfs_get_version(ctx) == 3);
    assert(nfs_set_version(ctx, 4) == 0);
    assert(nfs_get_version(ctx) == 4);
    struct nfs_url *url = nfs_parse_url_full(ctx, "nfs://127.0.0.1/export/sample.txt?version=3");
    assert(url && !strcmp(url->server, "127.0.0.1"));
    assert(!strcmp(url->path, "/export") && !strcmp(url->file, "/sample.txt"));
    assert(nfs_get_version(ctx) == 3);
    nfs_destroy_url(url);
    assert(!nfs_parse_url_full(ctx, "https://127.0.0.1/sample.txt"));
    assert(nfs_get_error(ctx));
    assert(nfs_get_fd(ctx) < 0);
    nfs_destroy_context(ctx);
    return 0;
}
