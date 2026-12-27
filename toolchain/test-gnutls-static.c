/* SPDX-License-Identifier: MIT */
#include <gnutls/gnutls.h>
#include <stdio.h>
#include <string.h>

/* Exerce IDNA2008 réellement, avec une entrée UTF-8 valide et une entrée invalide. */
static int check_idna(void)
{
    const char input[] = "b\xc3\xbc" "cher.example";
    const char expected[] = "xn--bcher-kva.example";
    const char invalid[] = "\xff.example";
    gnutls_datum_t encoded = { NULL, 0 };
    int ret = gnutls_idna_map(input, sizeof(input) - 1, &encoded, GNUTLS_IDNA_FORCE_2008);
    if (ret < 0) return 1;
    int ok = encoded.size == sizeof(expected) - 1 &&
             memcmp(encoded.data, expected, encoded.size) == 0;
    gnutls_free(encoded.data);
    encoded.data = NULL;
    encoded.size = 0;
    ret = gnutls_idna_map(invalid, sizeof(invalid) - 1, &encoded, GNUTLS_IDNA_FORCE_2008);
    if (ret >= 0) {
        gnutls_free(encoded.data);
        return 2;
    }
    printf("IDNA2008: valide=%d invalide=%d\n", ok, ret);
    return ok ? 0 : 3;
}

static int prepare_client(gnutls_certificate_credentials_t *cred, gnutls_session_t *session,
                          const char *hostname)
{
    int ret = gnutls_certificate_allocate_credentials(cred);
    if (ret < 0) return ret;
    /* The configured PKCS#11 trust store is the sole source of roots. */
    ret = gnutls_certificate_set_x509_system_trust(*cred);
    if (ret < 0) return ret;
    ret = gnutls_init(session, GNUTLS_CLIENT);
    if (ret < 0) return ret;
    ret = gnutls_set_default_priority(*session);
    if (ret < 0) return ret;
    ret = gnutls_credentials_set(*session, GNUTLS_CRD_CERTIFICATE, *cred);
    if (ret < 0) return ret;
    ret = gnutls_server_name_set(*session, GNUTLS_NAME_DNS, hostname, strlen(hostname));
    if (ret < 0) return ret;
    gnutls_session_set_verify_cert(*session, hostname, 0);
    return 0;
}

#ifdef __ORBIS__
int main(void)
{
    gnutls_certificate_credentials_t cred = NULL;
    gnutls_session_t session = NULL;
    if (strcmp(gnutls_check_version(NULL), "3.8.14") != 0) return 1;
    if (gnutls_global_init() < 0) return 2;
    int ret = check_idna() == 0 ? prepare_client(&cred, &session, "localhost") : -1;
    if (session) gnutls_deinit(session);
    if (cred) gnutls_certificate_free_credentials(cred);
    gnutls_global_deinit();
    return ret < 0 ? 3 : 0;
}
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>

struct Server {
    int listener;
    const char *cert;
    const char *key;
    int result;
};

static int handshake(gnutls_session_t s)
{
    int ret;
    do ret = gnutls_handshake(s);
    while (ret == GNUTLS_E_INTERRUPTED || ret == GNUTLS_E_AGAIN);
    return ret;
}

static void *serve(void *arg)
{
    struct Server *server = (struct Server *)arg;
    gnutls_certificate_credentials_t cred = NULL;
    gnutls_session_t session = NULL;
    int fd = accept(server->listener, NULL, NULL);
    server->result = -1;
    if (fd < 0) goto cleanup;
    if (gnutls_certificate_allocate_credentials(&cred) < 0) goto cleanup;
    if (gnutls_certificate_set_x509_key_file(cred, server->cert, server->key, GNUTLS_X509_FMT_PEM) < 0) goto cleanup;
    if (gnutls_init(&session, GNUTLS_SERVER) < 0) goto cleanup;
    if (gnutls_set_default_priority(session) < 0) goto cleanup;
    if (gnutls_credentials_set(session, GNUTLS_CRD_CERTIFICATE, cred) < 0) goto cleanup;
    gnutls_transport_set_int(session, fd);
    gnutls_handshake_set_timeout(session, 3000);
    int ret = handshake(session);
    if (ret < 0) {
        server->result = ret;
        goto cleanup;
    }
    unsigned char byte = 0;
    if (gnutls_record_recv(session, &byte, 1) != 1 || byte != 0x54) goto cleanup;
    if (gnutls_record_send(session, &byte, 1) != 1) goto cleanup;
    server->result = 0;
cleanup:
    if (session) gnutls_deinit(session);
    if (cred) gnutls_certificate_free_credentials(cred);
    if (fd >= 0) close(fd);
    return NULL;
}

static int test_case(const char *cert, const char *key, const char *hostname, unsigned int rejected_status)
{
    struct Server server = { .listener = -1, .cert = cert, .key = key, .result = -1 };
    gnutls_certificate_credentials_t cred = NULL;
    gnutls_session_t session = NULL;
    int rc = 1, fd = -1, started = 0;
    pthread_t thread;
    struct sockaddr_in address;
    socklen_t address_len = sizeof(address);
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(0);

    int ret = prepare_client(&cred, &session, hostname);
    if (ret < 0) goto cleanup;
    server.listener = socket(AF_INET, SOCK_STREAM, 0);
    if (server.listener < 0 || bind(server.listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(server.listener, 1) < 0 || getsockname(server.listener, (struct sockaddr *)&address, &address_len) < 0)
        goto cleanup;
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0 || connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0) goto cleanup;
    if (pthread_create(&thread, NULL, serve, &server) != 0) goto cleanup;
    started = 1;
    gnutls_transport_set_int(session, fd);
    gnutls_handshake_set_timeout(session, 3000);
    ret = handshake(session);
    unsigned int status = gnutls_session_get_verify_cert_status(session);
    if (rejected_status) {
        if (ret == GNUTLS_E_CERTIFICATE_VERIFICATION_ERROR &&
            (status & rejected_status) == rejected_status) rc = 0;
    } else if (ret == 0 && status == 0) {
        unsigned char byte = 0x54;
        if (gnutls_record_send(session, &byte, 1) == 1 &&
            gnutls_record_recv(session, &byte, 1) == 1 && byte == 0x54) rc = 0;
    }
    printf("TLS hostname=%s handshake=%d verify=0x%x expected=0x%x result=%d\n",
           hostname, ret, status, rejected_status, rc);
cleanup:
    if (fd >= 0) { shutdown(fd, SHUT_RDWR); close(fd); }
    if (server.listener >= 0) close(server.listener);
    if (started) pthread_join(thread, NULL);
    if (!rejected_status && server.result != 0) rc = 1;
    if (session) gnutls_deinit(session);
    if (cred) gnutls_certificate_free_credentials(cred);
    return rc;
}

int main(int argc, char **argv)
{
    if (argc != 5 && argc != 6) return 2;
    if (strcmp(gnutls_check_version(NULL), "3.8.14") != 0) return 3;
    int no_trust = argc == 6 && strcmp(argv[5], "--no-trust") == 0;
    if (argc == 6 && !no_trust) return 4;
    signal(SIGPIPE, SIG_IGN);
    alarm(20);
    if (gnutls_global_init() < 0) return 5;
    int rc = check_idna();
    if (rc) {
        gnutls_global_deinit();
        alarm(0);
        return rc;
    }
    if (no_trust) {
        rc = test_case(argv[1], argv[2], "localhost", GNUTLS_CERT_SIGNER_NOT_FOUND);
    } else {
        rc = test_case(argv[1], argv[2], "localhost", 0) ||
             test_case(argv[1], argv[2], "wrong.invalid", GNUTLS_CERT_UNEXPECTED_OWNER) ||
             test_case(argv[3], argv[4], "localhost", GNUTLS_CERT_SIGNER_NOT_FOUND);
    }
    gnutls_global_deinit();
    alarm(0);
    return rc;
}
#endif
