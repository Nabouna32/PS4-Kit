/* SPDX-License-Identifier: MIT */
#include <openssl/ssl.h>
#include <openssl/evp.h>
#include <openssl/provider.h>
#include <openssl/comp.h>
#include <openssl/err.h>
#include <zlib.h>
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int crypto_test(void)
{
    static const unsigned char expected_sha[32] = {
        0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad
    };
    static const unsigned char plain[] = "ps4kit probe";
    unsigned char sha[32], encrypted[64], decoded[64], tag[16];
    const unsigned char key[16] = {0}, iv[12] = {0};
    size_t sha_len = 0;
    int a, b, size, ok = 0;
    EVP_CIPHER *cipher = EVP_CIPHER_fetch(NULL, "AES-128-GCM", NULL);
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!cipher || !ctx ||
        !EVP_Q_digest(NULL, "SHA256", NULL, "abc", 3, sha, &sha_len) ||
        sha_len != sizeof(sha) || memcmp(sha, expected_sha, sizeof(sha)) != 0)
        goto done;
    if (!EVP_EncryptInit_ex(ctx, cipher, NULL, key, iv) ||
        !EVP_EncryptUpdate(ctx, encrypted, &a, plain, sizeof(plain)) ||
        !EVP_EncryptFinal_ex(ctx, encrypted + a, &b) ||
        !EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, sizeof(tag), tag))
        goto done;
    size = a + b;
    if (!EVP_DecryptInit_ex(ctx, cipher, NULL, key, iv) ||
        !EVP_DecryptUpdate(ctx, decoded, &a, encrypted, size) ||
        !EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, sizeof(tag), tag) ||
        !EVP_DecryptFinal_ex(ctx, decoded + a, &b) ||
        a + b != (int)sizeof(plain) || memcmp(decoded, plain, sizeof(plain)) != 0)
        goto done;
    tag[0] ^= 1;
    if (!EVP_DecryptInit_ex(ctx, cipher, NULL, key, iv) ||
        !EVP_DecryptUpdate(ctx, decoded, &a, encrypted, size) ||
        !EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, sizeof(tag), tag) ||
        EVP_DecryptFinal_ex(ctx, decoded + a, &b) > 0)
        goto done;
    ok = 1;
done:
    EVP_CIPHER_CTX_free(ctx);
    EVP_CIPHER_free(cipher);
    return ok;
}

static int zlib_test(void)
{
    if (strcmp(zlibVersion(), ZLIB_VERSION) != 0) return 0;
    unsigned char input[256], encoded[512], decoded[256];
    COMP_METHOD *method = COMP_zlib();
    if (!method) return 0;
    COMP_CTX *encoder = COMP_CTX_new(method);
    COMP_CTX *decoder = COMP_CTX_new(method);
    memset(input, 'x', sizeof(input));
    int n = encoder ? COMP_compress_block(encoder, encoded, sizeof(encoded), input, sizeof(input)) : -1;
    int out = n > 0 && decoder ? COMP_expand_block(decoder, decoded, sizeof(decoded), encoded, (unsigned)n) : -1;
    COMP_CTX_free(decoder);
    COMP_CTX_free(encoder);
    return out == (int)sizeof(input) && memcmp(input, decoded, sizeof(input)) == 0;
}

struct server_args {
    SSL_CTX *ctx;
    int listener;
    int expected_success;
    int ok;
};

static void *serve(void *opaque)
{
    struct server_args *args = (struct server_args *)opaque;
    SSL *ssl = NULL;
    int fd = accept(args->listener, NULL, NULL);
    if (fd < 0) return NULL;
    ssl = SSL_new(args->ctx);
    if (!ssl || !SSL_set_fd(ssl, fd)) goto done;
    int handshake;
    handshake = SSL_accept(ssl);
    if (!args->expected_success) {
        args->ok = handshake <= 0;
    } else if (handshake == 1) {
        char msg[4];
        args->ok = SSL_read(ssl, msg, sizeof(msg)) == (int)sizeof(msg) &&
            memcmp(msg, "ping", sizeof(msg)) == 0 && SSL_write(ssl, "pong", 4) == 4;
        if (args->ok) SSL_shutdown(ssl);
    }
done:
    SSL_free(ssl);
    close(fd);
    return NULL;
}

static int tls_case(SSL_CTX *server, const char *root, const char *name, long expected)
{
    SSL_CTX *ctx = NULL;
    SSL *ssl = NULL;
    int listener = -1, fd = -1, joined = 0, started = 0, ok = 0;
    pthread_t thread;
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    long verify;
    int handshake;
    struct server_args args = { server, -1, expected == X509_V_OK, 0 };
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    listener = socket(AF_INET, SOCK_STREAM, 0);
    fd = socket(AF_INET, SOCK_STREAM, 0);
    ctx = SSL_CTX_new(TLS_client_method());
    if (listener < 0 || fd < 0 || !ctx ||
        !SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION) ||
        !SSL_CTX_load_verify_locations(ctx, root, NULL) ||
        bind(listener, (const struct sockaddr *)&addr, sizeof(addr)) != 0 ||
        getsockname(listener, (struct sockaddr *)&addr, &len) != 0 ||
        listen(listener, 1) != 0)
        goto done;
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
    ssl = SSL_new(ctx);
    if (!ssl || !SSL_set1_host(ssl, name) || !SSL_set_fd(ssl, fd) ||
        connect(fd, (const struct sockaddr *)&addr, sizeof(addr)) != 0)
        goto done;
    args.listener = listener;
    if (pthread_create(&thread, NULL, serve, &args) != 0)
        goto done;
    started = 1;
    handshake = SSL_connect(ssl);
    verify = SSL_get_verify_result(ssl);
    if (expected == X509_V_OK) {
        char msg[4];
        ok = handshake == 1 && verify == expected &&
            SSL_version(ssl) >= TLS1_2_VERSION &&
            SSL_write(ssl, "ping", 4) == 4 &&
            SSL_read(ssl, msg, sizeof(msg)) == (int)sizeof(msg) &&
            memcmp(msg, "pong", sizeof(msg)) == 0;
        if (ok) SSL_shutdown(ssl);
    } else {
        ok = handshake <= 0 && verify == expected;
    }
    printf("TLS %s : verify=%ld attendu=%ld\n", name, verify, expected);
done:
    SSL_free(ssl);
    if (fd >= 0) close(fd);
    if (started) joined = pthread_join(thread, NULL) == 0;
    if (listener >= 0) close(listener);
    SSL_CTX_free(ctx);
    if (ok && joined && args.ok) {
        int stopped = socket(AF_INET, SOCK_STREAM, 0);
        if (stopped < 0) return 0;
        int refused = connect(stopped, (const struct sockaddr *)&addr, sizeof(addr)) < 0 && errno == ECONNREFUSED;
        close(stopped);
        return refused;
    }
    return 0;
}

static int runtime_paths(const char *root)
{
    char path[512];
    const char *config = OPENSSL_info(OPENSSL_INFO_CONFIG_DIR);
    const char *engines = OPENSSL_info(OPENSSL_INFO_ENGINES_DIR);
    const char *modules = OPENSSL_info(OPENSSL_INFO_MODULES_DIR);
    if (!config || !engines || !modules || strcmp(config, root)) return 0;
    int n = snprintf(path, sizeof(path), "%s/lib/engines-3", root);
    if (n < 0 || (size_t)n >= sizeof(path) || strcmp(path, engines)) return 0;
    n = snprintf(path, sizeof(path), "%s/lib/ossl-modules", root);
    if (n < 0 || (size_t)n >= sizeof(path) || strcmp(path, modules)) return 0;
    n = snprintf(path, sizeof(path), "%s/cert.pem", root);
    if (n < 0 || (size_t)n >= sizeof(path) || strcmp(path, X509_get_default_cert_file())) return 0;
    n = snprintf(path, sizeof(path), "%s/certs", root);
    if (n < 0 || (size_t)n >= sizeof(path) || strcmp(path, X509_get_default_cert_dir())) return 0;
    SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) return 0;
    int empty = sk_X509_OBJECT_num(X509_STORE_get0_objects(SSL_CTX_get_cert_store(ctx))) == 0;
    SSL_CTX_free(ctx);
    printf("Chemins runtime OpenSSL explicites ; confiance initiale vide : %s\n", empty ? "OK" : "ECHEC");
    return empty;
}

int main(int argc, char **argv)
{
    if (argc != 7) return 2;
    (void)signal(SIGPIPE, SIG_IGN);
    if (!OPENSSL_init_ssl(OPENSSL_INIT_NO_LOAD_CONFIG, NULL) ||
        OpenSSL_version_num() != OPENSSL_VERSION_NUMBER ||
        OPENSSL_version_major() != 3 || OPENSSL_version_minor() != 5 || OPENSSL_version_patch() != 10 || !runtime_paths(argv[6]))
        return 3;
    OSSL_PROVIDER *provider = OSSL_PROVIDER_load(NULL, "default");
    if (!provider || !crypto_test() || !zlib_test()) return 4;
    SSL_CTX *server = SSL_CTX_new(TLS_server_method());
    SSL_CTX *invalid = SSL_CTX_new(TLS_server_method());
    if (!server || !invalid ||
        SSL_CTX_use_certificate_file(invalid, argv[5], SSL_FILETYPE_PEM) == 1 ||
        !SSL_CTX_set_min_proto_version(server, TLS1_2_VERSION) ||
        !SSL_CTX_use_certificate_file(server, argv[1], SSL_FILETYPE_PEM) ||
        !SSL_CTX_use_PrivateKey_file(server, argv[2], SSL_FILETYPE_PEM) ||
        !SSL_CTX_check_private_key(server)) return 5;
    SSL_CTX_free(invalid);
    ERR_clear_error();
    int ok = tls_case(server, argv[3], "localhost", X509_V_OK) &&
        tls_case(server, argv[4], "localhost", X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY) &&
        tls_case(server, argv[3], "wrong.invalid", X509_V_ERR_HOSTNAME_MISMATCH) &&
        tls_case(server, argv[3], "localhost", X509_V_OK);
    SSL_CTX_free(server);
    OSSL_PROVIDER_unload(provider);
    if (!ok) return 6;
    puts("PASS OpenSSL 3.5.10 : SHA256, AES-GCM, zlib, TLS et refus explicites");
    return 0;
}
