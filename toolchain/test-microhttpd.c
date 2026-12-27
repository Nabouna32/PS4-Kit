/* SPDX-License-Identifier: MIT */
/* Témoin de qualification uniquement : écoute exclusivement sur la boucle locale. */
#include <microhttpd.h>
#include <gnutls/gnutls.h>
#include <gnutls/crypto.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char realm[] = "ps4kit-test";
static const char user[] = "probe-user";
static const char password[] = "probe-password";
static int marker;

static enum MHD_Result request(void *cls, struct MHD_Connection *connection,
                               const char *url, const char *method, const char *version,
                               const char *upload_data, size_t *upload_size, void **context)
{
    (void)cls; (void)version; (void)upload_data; (void)upload_size;
    if (*context != &marker) {
        *context = &marker;
        return MHD_YES;
    }
    if (strcmp(method, "GET") != 0) return MHD_NO;
    const char *body = "not found";
    unsigned status = MHD_HTTP_NOT_FOUND;
    int basic = 0, digest = 0, stale = 0;
    if (strcmp(url, "/public") == 0) {
        body = "ok"; status = MHD_HTTP_OK;
    } else if (strcmp(url, "/basic") == 0) {
        struct MHD_BasicAuthInfo *info = MHD_basic_auth_get_username_password3(connection);
        int allowed = info && info->username && info->password &&
            info->username_len == sizeof(user)-1 && info->password_len == sizeof(password)-1 &&
            memcmp(info->username, user, sizeof(user)-1) == 0 &&
            memcmp(info->password, password, sizeof(password)-1) == 0;
        if (info) MHD_free(info);
        body = allowed ? "ok" : "denied";
        status = allowed ? MHD_HTTP_OK : MHD_HTTP_UNAUTHORIZED;
        basic = !allowed;
    } else if (strcmp(url, "/digest") == 0) {
        enum MHD_DigestAuthResult auth = MHD_digest_auth_check3(connection, realm, user, password,
            60, 100, MHD_DIGEST_AUTH_MULT_QOP_AUTH, MHD_DIGEST_AUTH_MULT_ALGO3_SHA256);
        body = auth == MHD_DAUTH_OK ? "ok" : "denied";
        status = auth == MHD_DAUTH_OK ? MHD_HTTP_OK : MHD_HTTP_UNAUTHORIZED;
        digest = auth != MHD_DAUTH_OK;
        stale = auth == MHD_DAUTH_NONCE_STALE;
    }
    struct MHD_Response *response = MHD_create_response_from_buffer_static(strlen(body), body);
    if (!response) return MHD_NO;
    enum MHD_Result ret;
    if (basic) ret = MHD_queue_basic_auth_required_response3(connection, realm, MHD_YES, response);
    else if (digest) ret = MHD_queue_auth_required_response3(connection, realm, "probe", NULL, response,
        stale, MHD_DIGEST_AUTH_MULT_QOP_AUTH, MHD_DIGEST_AUTH_MULT_ALGO3_SHA256, MHD_NO, MHD_YES);
    else ret = MHD_queue_response(connection, status, response);
    MHD_destroy_response(response);
    return ret;
}

static struct MHD_Daemon *start(int tls, const char *key, const char *cert)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(0);
    unsigned char seed[32];
    if (gnutls_rnd(GNUTLS_RND_RANDOM, seed, sizeof(seed)) < 0) return NULL;
    unsigned flags = MHD_USE_INTERNAL_POLLING_THREAD | MHD_USE_ERROR_LOG;
    if (tls) {
        if (!key || !cert) return NULL;
        return MHD_start_daemon(flags | MHD_USE_TLS, 0, NULL, NULL, request, NULL,
            MHD_OPTION_SOCK_ADDR_LEN, (socklen_t)sizeof(addr), (const struct sockaddr *)&addr,
            MHD_OPTION_DIGEST_AUTH_RANDOM_COPY, sizeof(seed), seed,
            MHD_OPTION_NONCE_NC_SIZE, 16u,
            MHD_OPTION_HTTPS_MEM_KEY, key, MHD_OPTION_HTTPS_MEM_CERT, cert, MHD_OPTION_END);
    }
    return MHD_start_daemon(flags, 0, NULL, NULL, request, NULL,
        MHD_OPTION_SOCK_ADDR_LEN, (socklen_t)sizeof(addr), (const struct sockaddr *)&addr,
        MHD_OPTION_DIGEST_AUTH_RANDOM_COPY, sizeof(seed), seed,
        MHD_OPTION_NONCE_NC_SIZE, 16u, MHD_OPTION_END);
}

static char *read_pem(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char *result = NULL;
    if (fseek(f, 0, SEEK_END) == 0) {
        long size = ftell(f);
        if (size > 0 && size <= 65536 && fseek(f, 0, SEEK_SET) == 0) {
            result = (char *)malloc((size_t)size + 1);
            if (result && fread(result, 1, (size_t)size, f) == (size_t)size)
                result[size] = '\0';
            else {
                free(result);
                result = NULL;
            }
        }
    }
    fclose(f);
    return result;
}

int main(int argc, char **argv)
{
    int tls = argc == 4 && strcmp(argv[1], "https") == 0;
    if (!tls && (argc != 2 || strcmp(argv[1], "http") != 0)) return 2;
    if (strcmp(MHD_get_version(), "1.0.11") != 0 ||
        strcmp(gnutls_check_version(NULL), "3.8.14") != 0 ||
        !MHD_is_feature_supported(MHD_FEATURE_TLS) ||
        !MHD_is_feature_supported(MHD_FEATURE_BASIC_AUTH) ||
        !MHD_is_feature_supported(MHD_FEATURE_DIGEST_AUTH_SHA256)) return 3;
    if (gnutls_global_init() < 0) return 4;
    char *key = tls ? read_pem(argv[2]) : NULL;
    char *cert = tls ? read_pem(argv[3]) : NULL;
    struct MHD_Daemon *daemon = start(tls, key, cert);
    int rc = 5;
    if (daemon) {
        const union MHD_DaemonInfo *info = MHD_get_daemon_info(daemon, MHD_DAEMON_INFO_BIND_PORT);
        if (info && info->port) {
            printf("%u\n", (unsigned)info->port);
            fflush(stdout);
            rc = getchar() == 'q' ? 0 : 6;
        }
        MHD_stop_daemon(daemon);
    }
    free(cert);
    free(key);
    gnutls_global_deinit();
    return rc;
}
