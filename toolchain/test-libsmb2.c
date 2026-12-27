/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <time.h>
#include <sys/types.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include <zlib.h>

#ifndef LIBSMB2_SRVSVC_V2
#error "libsmb2 share enumeration API v2 required"
#endif
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "libsmb2 probe : %s\n", #expr); return 1; } } while (0)

static int callbacks;
static void unexpected(struct smb2_context *ctx, int status, void *result, void *opaque)
{
    (void)ctx; (void)status; (void)result; (void)opaque;
    ++callbacks;
}

int main(void)
{
    CHECK(!strcmp(zlibVersion(), ZLIB_VERSION));
    struct smb2_libversion version;
    smb2_get_libsmb2Version(&version);
    CHECK(version.major_version == 7 && version.minor_version == 0 && version.patch_version == 0);
    struct smb2_context *ctx = smb2_init_context();
    CHECK(ctx != NULL);
    smb2_set_user(ctx, "fixture");
    smb2_set_password(ctx, "synthetic-only");
    smb2_set_authentication(ctx, SMB2_SEC_NTLMSSP);
    smb2_set_version(ctx, SMB2_VERSION_0311);
    smb2_set_security_mode(ctx, SMB2_NEGOTIATE_SIGNING_ENABLED | SMB2_NEGOTIATE_SIGNING_REQUIRED);
    smb2_set_sign(ctx, 1);
    smb2_set_seal(ctx, 1);
    struct smb2_url *url = smb2_parse_url(ctx, "smb://fixture@127.0.0.1/share/file");
    CHECK(url && !strcmp(url->server, "127.0.0.1") && !strcmp(url->share, "share"));
    smb2_destroy_url(url);
    CHECK(smb2_parse_url(ctx, "http://127.0.0.1/share") == NULL);
    CHECK(smb2_share_enum_async(ctx, (enum smb2_share_info_level)3, unexpected, NULL) == -EINVAL);
    CHECK(smb2_share_enum_sync(ctx, (enum smb2_share_info_level)3) == NULL);
    for (int level = 0; level <= 2; ++level)
        CHECK(smb2_share_enum_async(ctx, (enum smb2_share_info_level)level, unexpected, NULL) == -EINVAL);
    CHECK(callbacks == 0);
    smb2_destroy_context(ctx);
    puts("libsmb2 7.0.0 : version, URL, API srvsvc v2 et refus sans connexion");
    return 0;
}
