// SPDX-License-Identifier: MIT
// Chaque appel conserve le retour brut et errno, sans adresse dans les traces.
static int net_result(FILE *file, const char *name, int rc)
{
    int error = rc < 0 ? errno : 0;
    return trace(file, name, rc, error) && rc >= 0;
}

static struct sockaddr_in endpoint(uint32_t address)
{
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(55353)};
#ifdef __ORBIS__
    addr.sin_len = sizeof(addr);
#endif
    addr.sin_addr.s_addr = htonl(address);
    return addr;
}

_Static_assert(sizeof(struct sockaddr_in) == 16 &&
               offsetof(struct sockaddr_in, sin_port) == 2 &&
               offsetof(struct sockaddr_in, sin_addr) == 4, "IPv4 ABI");

// Mesures indépendantes, sans réutilisation, sans émission ni adhésion.
static int measure_bind(FILE *file, struct in_addr address, uint16_t port)
{
    struct sockaddr_in local = endpoint(INADDR_ANY);
    local.sin_addr = address;
    local.sin_port = htons(port);
    int logged = trace(file, address.s_addr ? "BIND_LOCAL" : "BIND_ANY", 0, port);
    const unsigned char *wire = (const unsigned char *)&local.sin_port;
    unsigned encoded = (wire[0] << 8) | wire[1];
    logged &= trace(file, "PORT_WIRE", encoded == port ? 0 : -1, encoded);
    if (!logged || encoded != port) return 0;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    int opened = net_result(file, "TEST_SOCKET", fd);
    if (fd < 0) return 0;
    int rc = bind(fd, (struct sockaddr *)&local, sizeof local);
    logged &= trace(file, "TEST_BIND", rc, rc < 0 ? errno : 0);
    // Un refus est un résultat du diagnostic, distinct du verdict sur port automatique.
    return net_result(file, "TEST_CLOSE", close(fd)) && opened && logged;
}

static int measure_ports(FILE *file, struct in_addr address)
{
    static const uint16_t ports[] = {0, 5353, 55353};
    struct in_addr any = {0};
    int ok = 1;
    for (unsigned i = 0; i < sizeof ports / sizeof *ports; ++i) {
        ok &= measure_bind(file, any, ports[i]);
        ok &= measure_bind(file, address, ports[i]);
    }
    return ok;
}

static int open_member(FILE *file, int *fd, struct ip_mreq *group, int *joined)
{
    *fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (!net_result(file, "SOCKET", *fd))
        return 0;
    struct sockaddr_in local = endpoint(INADDR_ANY);
    local.sin_port = 0;
    unsigned char ttl = 255;
#ifdef __ORBIS__
    // Hypothèse BSD isolée de l'export, à comparer aux valeurs publiques.
    enum { IF_OPT = 9, TTL_OPT = 10 };
#else
    enum { IF_OPT = IP_MULTICAST_IF, TTL_OPT = IP_MULTICAST_TTL };
#endif
    int ok = net_result(file, "IF", setsockopt(*fd, IPPROTO_IP, IF_OPT,
                                           &group->imr_interface, sizeof(group->imr_interface)));
    ok &= net_result(file, "TTL255", setsockopt(*fd, IPPROTO_IP, TTL_OPT, &ttl, sizeof ttl));
    if (!net_result(file, "BIND_AUTO", bind(*fd, (struct sockaddr *)&local, sizeof local)))
        return 0;
    socklen_t len = sizeof local;
    if (!net_result(file, "ASSIGNED", getsockname(*fd, (struct sockaddr *)&local, &len)) ||
        len != sizeof local || local.sin_family != AF_INET || !local.sin_port ||
        !trace(file, "AUTO_PORT", 0, ntohs(local.sin_port))) return 0;
    int rc = setsockopt(*fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, group, sizeof *group);
    *joined = rc == 0;
    return net_result(file, "JOIN", rc) && ok;
}

static int close_member(FILE *file, int fd, struct ip_mreq *group, int joined)
{
    if (fd < 0) return 0;
    int ok = joined && net_result(file, "LEAVE", setsockopt(fd, IPPROTO_IP,
                                                          IP_DROP_MEMBERSHIP, group, sizeof *group));
    return net_result(file, "CLOSE", close(fd)) && ok;
}

static int exchange(FILE *file, int fd, int phase)
{
    struct sockaddr_in dest = endpoint(0xe00000fbU);
    // Question DNS A pour un nom réservé, distincte pour chaque sens et phase.
    unsigned char query[] = {0,0,0,0,0,1,0,0,0,0,0,0, 7,'k','i','t','8','q','0','0',
                             7,'i','n','v','a','l','i','d',0,0,1,0,1};
    query[19] += phase;
    int n = sendto(fd, query, sizeof query, 0, (struct sockaddr *)&dest, sizeof dest);
    if (!net_result(file, "SEND", n) || n != sizeof query) return 0;
    query[17] = 'r';
    struct pollfd p = {.fd=fd, .events=POLLIN};
    for (int attempt = 0; attempt < 40; ++attempt) {
        int ready = poll(&p, 1, 100);
        if (!net_result(file, "POLL", ready)) return 0;
        if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            trace(file, "POLL_ERROR", -1, p.revents);
            return 0;
        }
        if (!(p.revents & POLLIN)) continue;
        struct sockaddr_in from = {0};
        socklen_t len = sizeof from;
        unsigned char buf[sizeof query + 1];
        n = recvfrom(fd, buf, sizeof buf, MSG_DONTWAIT, (struct sockaddr *)&from, &len);
        if (!net_result(file, "RECV", n)) return 0;
        if (len == sizeof from && from.sin_family == AF_INET &&
            from.sin_addr.s_addr == htonl(PEER_IP) && from.sin_port == dest.sin_port &&
            n == sizeof query && !memcmp(buf, query, sizeof query))
            return trace(file, "PEER_OK", 0, phase);
    }
    trace(file, "PEER_TIMEOUT", -1, phase);
    return 0;
}

static int multicast(FILE *file)
{
    struct sockaddr_in peer = endpoint(PEER_IP), local = {0};
    socklen_t len = sizeof local;
    int route = socket(AF_INET, SOCK_DGRAM, 0);
    if (!net_result(file, "ROUTE_SOCKET", route)) {
        if (route >= 0) close(route);
        return 0;
    }
    int ok = net_result(file, "ROUTE", connect(route, (struct sockaddr *)&peer, sizeof peer));
    ok &= net_result(file, "LOCAL", getsockname(route, (struct sockaddr *)&local, &len));
#ifdef __ORBIS__
    // Comparaison indépendante sur le socket de routage, jamais utilisé pour émettre.
    if (ok && len == sizeof local && local.sin_addr.s_addr) {
        unsigned char ttl = 255;
        int rc = setsockopt(route, IPPROTO_IP, IP_MULTICAST_IF, &local.sin_addr, sizeof local.sin_addr);
        ok &= trace(file, "SDK_IF", rc, rc < 0 ? errno : 0);
        rc = setsockopt(route, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof ttl);
        ok &= trace(file, "SDK_TTL", rc, rc < 0 ? errno : 0);
    }
#endif
    ok &= net_result(file, "ROUTE_CLOSE", close(route));
    if (!ok || len != sizeof local || !local.sin_addr.s_addr) return 0;
#ifdef __ORBIS__
    if (local.sin_addr.s_addr == peer.sin_addr.s_addr) return 0;
#endif
    struct ip_mreq group = {.imr_interface = local.sin_addr};
    group.imr_multiaddr.s_addr = htonl(0xe00000fbU);
    ok = measure_ports(file, local.sin_addr);
    for (int phase = 1; phase <= 2; ++phase) {
        int fd = -1, joined = 0;
        ok &= trace(file, "PHASE", 0, phase);
        int active = open_member(file, &fd, &group, &joined);
        ok &= active && exchange(file, fd, phase);
        ok &= close_member(file, fd, &group, joined);
    }
    return ok;
}
