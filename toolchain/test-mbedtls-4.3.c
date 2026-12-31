// SPDX-License-Identifier: MIT
#include <psa/crypto.h>
#include <mbedtls/ssl.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/version.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { unsigned char bytes[65536]; size_t size; } Pipe;
typedef struct { Pipe *in, *out; } Endpoint;
static int send_data(void *ctx, const unsigned char *data, size_t size)
{
    Endpoint *e = ctx;
    if (size > sizeof e->out->bytes - e->out->size)
        return MBEDTLS_ERR_SSL_WANT_WRITE;
    memcpy(e->out->bytes + e->out->size, data, size);
    e->out->size += size;
    return (int)size;
}
static int recv_data(void *ctx, unsigned char *data, size_t size)
{
    Endpoint *e = ctx;
    if (!e->in->size) return MBEDTLS_ERR_SSL_WANT_READ;
    if (size > e->in->size) size = e->in->size;
    memcpy(data, e->in->bytes, size);
    memmove(e->in->bytes, e->in->bytes + size, e->in->size - size);
    e->in->size -= size;
    return (int)size;
}
static int retry(int rc) { return rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE; }
static void handshake(int wrong)
{
    const unsigned char identity[] = "kit-test";
    unsigned char client_key[32], server_key[32];
    memset(client_key, 0x61, sizeof client_key);
    memcpy(server_key, client_key, sizeof server_key);
    if (wrong) server_key[0] ^= 1;
    mbedtls_ssl_context client, server;
    mbedtls_ssl_config cc, sc;
    mbedtls_ssl_init(&client); mbedtls_ssl_init(&server);
    mbedtls_ssl_config_init(&cc); mbedtls_ssl_config_init(&sc);
    assert(mbedtls_ssl_config_defaults(&cc, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) == 0);
    assert(mbedtls_ssl_config_defaults(&sc, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) == 0);
    mbedtls_ssl_conf_min_tls_version(&cc, MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_max_tls_version(&cc, MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_min_tls_version(&sc, MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_max_tls_version(&sc, MBEDTLS_SSL_VERSION_TLS1_2);
    const int suites[] = {MBEDTLS_TLS_PSK_WITH_AES_128_GCM_SHA256, 0};
    mbedtls_ssl_conf_ciphersuites(&cc, suites);
    mbedtls_ssl_conf_ciphersuites(&sc, suites);
    assert(mbedtls_ssl_conf_psk(&cc, client_key, sizeof client_key, identity, sizeof identity-1) == 0);
    assert(mbedtls_ssl_conf_psk(&sc, server_key, sizeof server_key, identity, sizeof identity-1) == 0);
    assert(mbedtls_ssl_setup(&client,&cc)==0 && mbedtls_ssl_setup(&server,&sc)==0);
    Pipe cs = {0}, ss = {0};
    Endpoint c = {&ss,&cs}, s = {&cs,&ss};
    mbedtls_ssl_set_bio(&client, &c, send_data, recv_data, NULL);
    mbedtls_ssl_set_bio(&server, &s, send_data, recv_data, NULL);
    int cr=MBEDTLS_ERR_SSL_WANT_READ, sr=MBEDTLS_ERR_SSL_WANT_READ, error=0;
    for (unsigned i=0; i<128 && (cr || sr); ++i) {
        if (cr) cr=mbedtls_ssl_handshake(&client);
        if (cr && !retry(cr)) { error=cr; break; }
        if (sr) sr=mbedtls_ssl_handshake(&server);
        if (sr && !retry(sr)) { error=sr; break; }
    }
    if (wrong) assert(error != 0 && (cr || sr));
    else {
        assert(!error && !cr && !sr);
        const unsigned char msg[] = "PS4-Kit TLS test";
        unsigned char received[sizeof msg];
        assert(mbedtls_ssl_write(&client,msg,sizeof msg)==(int)sizeof msg);
        assert(mbedtls_ssl_read(&server,received,sizeof received)==(int)sizeof msg);
        assert(!memcmp(msg,received,sizeof msg));
    }
    mbedtls_ssl_free(&client); mbedtls_ssl_free(&server);
    mbedtls_ssl_config_free(&cc); mbedtls_ssl_config_free(&sc);
}
int main(void)
{
    assert(MBEDTLS_VERSION_NUMBER == 0x04030000);
    assert(psa_crypto_init() == PSA_SUCCESS);
    unsigned char digest[32], rng[32];
    size_t written;
    const unsigned char wanted[32] = {0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    assert(psa_hash_compute(PSA_ALG_SHA_256,(const unsigned char *)"abc",3,digest,sizeof digest,&written)==PSA_SUCCESS);
    assert(written==sizeof digest && !memcmp(digest,wanted,sizeof digest));
    assert(psa_generate_random(rng,sizeof rng)==PSA_SUCCESS);
    mbedtls_net_context net;
    mbedtls_net_init(&net); mbedtls_net_free(&net); // link net backend, no socket opened
    handshake(0); handshake(1);
    puts("PASS SHA-256, PSA RNG call, in-memory TLS PSK transfer and wrong-key refusal");
}
