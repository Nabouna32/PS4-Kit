// SPDX-License-Identifier: MIT
// Comparaison indépendante des interfaces publiques, sans émission ni partage.
#ifdef __ORBIS__
#include <orbis/Net.h>
#endif

_Static_assert(sizeof(OrbisNetSockaddr) == sizeof(struct sockaddr_in), "IPv4 native");
_Static_assert(ORBIS_NET_AF_INET == AF_INET && ORBIS_NET_SOCK_DGRAM == SOCK_DGRAM, "UDP");

static int native_bind(FILE *file, struct sockaddr_in local, uint16_t port)
{
    OrbisNetSockaddr address;
    local.sin_port = htons(port);
    memcpy(&address, &local, sizeof address);
    int logged = trace(file, local.sin_addr.s_addr ? "NATIVE_LOCAL" : "NATIVE_ANY", 0, port);
    OrbisNetId fd = sceNetSocket("KitA09", ORBIS_NET_AF_INET, ORBIS_NET_SOCK_DGRAM, 0);
    logged &= trace(file, "NATIVE_SOCKET", fd, 0);
    if (fd < 0) return 0;
    int rc = sceNetBind(fd, &address, sizeof address);
    logged &= trace(file, "NATIVE_BIND", rc, port);
    if (!rc) {
        OrbisNetSockaddr actual = {0};
        OrbisNetSocklen_t length = sizeof actual;
        rc = sceNetGetsockname(fd, &actual, &length);
        logged &= trace(file, "NATIVE_NAME", rc, length);
        struct sockaddr_in result;
        memcpy(&result, &actual, sizeof result);
        int valid = !rc && length == sizeof actual && result.sin_family == AF_INET &&
                    result.sin_addr.s_addr == local.sin_addr.s_addr && result.sin_port &&
                    (!port || result.sin_port == local.sin_port);
        logged &= trace(file, "NATIVE_PORT", valid ? 0 : -1, ntohs(result.sin_port)) && valid;
    } else if (!port) {
        logged = 0;
    }
    rc = sceNetSocketClose(fd);
    return trace(file, "NATIVE_CLOSE", rc, port) && !rc && logged;
}

static int native_matrix(FILE *file, struct in_addr address)
{
    int rc = sceNetInit();
    int ok = trace(file, "NATIVE_INIT", rc, 0);
    if (rc) return 0;
    const uint16_t ports[] = {0, 5353, 55353};
    struct sockaddr_in any = endpoint(INADDR_ANY), local = any;
    local.sin_addr = address;
    for (unsigned i = 0; i < sizeof ports / sizeof *ports; ++i) {
        ok &= native_bind(file, any, ports[i]);
        ok &= native_bind(file, local, ports[i]);
    }
    sceNetTerm();
    return trace(file, "NATIVE_TERM_CALLED", 0, 0) && ok;
}
