/* SPDX-License-Identifier: MIT */
/* Chemins internes de sécurité : aucune connexion. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include <smb2/libsmb2-raw.h>
#include "libsmb2-private.h"
#include "ntlmssp.h"
#include "smb3-seal.h"
#include "smb2-signing.h"
static int fail_entropy, entropy_calls, sign_calls, callback_calls;
int __real_RAND_bytes(unsigned char *, int);
int __wrap_RAND_bytes(unsigned char *buf, int n)
{
    if (fail_entropy) {
        ++entropy_calls;
        memset(buf, 0x55, (size_t)n);
        return 0;
    }
    return __real_RAND_bytes(buf, n);
}
int __wrap_smb2_pdu_add_signature(struct smb2_context *ctx, struct smb2_pdu *pdu)
{
    (void)ctx; (void)pdu; ++sign_calls; return -1;
}
static void aborted(struct smb2_context *ctx, int status, void *data, void *opaque)
{
    (void)ctx; (void)opaque;
    if ((uint32_t)status == SMB2_STATUS_SHUTDOWN && !data) ++callback_calls;
}
#define CHECK(e) do { if (!(e)) { fprintf(stderr, "sécurité : %s\n", #e); return 1; } } while (0)
int main(void)
{
    struct smb2_context *ctx = smb2_init_context();
    CHECK(ctx);
    ctx->seal = 1;
    ctx->enc_keys_ready = 1;
    struct smb2_pdu pdu = {0};
    pdu.seal = 1;
    fail_entropy = 1;
    CHECK(smb3_encrypt_pdu(ctx, &pdu) == -1 && errno == EIO);
    CHECK(entropy_calls == 1 && !pdu.crypt && !pdu.crypt_len);
    CHECK(strstr(smb2_get_error(ctx), "nonce entropy"));
    fail_entropy = 0;
    ctx->seal = 0;
    ctx->sign = 1;
    struct smb2_pdu *queued = smb2_cmd_echo_async(ctx, aborted, NULL);
    CHECK(queued);
    smb2_queue_pdu(ctx, queued);
    CHECK(sign_calls == 1 && callback_calls == 1 && !ctx->outqueue && !ctx->waitqueue);
    CHECK(strstr(smb2_get_error(ctx), "PDU not sent"));
    ctx->sign = 0;

    /* Produire un vrai NEGOTIATE en mémoire, puis refuser le challenge serveur. */
    const char challenge[8] = {0};
    struct auth_data *client = ntlmssp_init_context("fixture", "synthetic-only",
                                            "WORKGROUP", "fixture", challenge);
    struct auth_data *server = ntlmssp_init_context("fixture", "synthetic-only",
                                            "WORKGROUP", "fixture", challenge);
    CHECK(client && server);
    uint8_t *input = NULL, *output = NULL;
    uint16_t input_len = 0, output_len = 0;
    CHECK(!ntlmssp_generate_blob(NULL,ctx,time(NULL),client,NULL,0,&input,&input_len));
    CHECK(input && input_len >= 12);
    struct smb2_server fixture = {0};
    ctx->owning_server = &fixture;
    fail_entropy = 1;
    entropy_calls = 0;
    CHECK(ntlmssp_generate_blob(&fixture,ctx,time(NULL),server,input,input_len,
                               &output,&output_len) == -1);
    CHECK(entropy_calls == 1 && !output && !output_len);
    CHECK(strstr(smb2_get_error(ctx), "can not encode challenge"));
    fail_entropy = 0;
    ctx->owning_server = NULL;
    ntlmssp_destroy_context(server);
    ntlmssp_destroy_context(client);
    smb2_destroy_context(ctx);
    puts("SMB : nonce/challenge refusés sur CSPRNG défaillant, PDU non signé jamais mis en file");
    return 0;
}
