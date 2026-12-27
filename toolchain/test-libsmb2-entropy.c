/* SPDX-License-Identifier: MIT */
/* Test hôte, aucune connexion ni donnée utilisateur. */
#include <errno.h>
#include <stdint.h>
#include <time.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

extern int smb2_random_bytes(void *buf, size_t len);
int __real_RAND_bytes(unsigned char *buf, int num);
static int calls, fail_at;
int __wrap_RAND_bytes(unsigned char *buf, int num)
{
    if (++calls == fail_at) {
        memset(buf, 0xa5, (size_t)num);
        return 0;
    }
    return __real_RAND_bytes(buf, num);
}
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "libsmb2 entropy : %s errno=%d\n", #expr, errno); return 1; } } while (0)

int main(void)
{
    unsigned char bytes[32];
    memset(bytes, 0xa5, sizeof(bytes));
    calls = 0; fail_at = 1;
    CHECK(smb2_random_bytes(bytes, sizeof(bytes)) == -1 && errno == EIO);
    for (size_t i = 0; i < sizeof(bytes); ++i) CHECK(bytes[i] == 0);
    for (int failure = 1; failure <= 3; ++failure) {
        calls = 0; fail_at = failure;
        errno = 0;
        CHECK(smb2_init_context() == NULL && errno == EIO && calls == failure);
    }
    calls = 0; fail_at = 0;
    struct smb2_context *ctx = smb2_init_context();
    CHECK(ctx != NULL && calls == 3);
    smb2_destroy_context(ctx);
    puts("libsmb2 : RAND_bytes en echec, tampon efface et contexte refuse, source forte positive");
    return 0;
}
