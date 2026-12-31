// SPDX-License-Identifier: MIT
#pragma once
#include <ps4-kit/mdns.h>
#include <ps4-kit/socket.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

// One explicit legacy-unicast mDNS transaction (RFC 6762 §6.7).
// No multicast membership, fixed local port, publication or background thread.
// Callers serialize access, supply monotonic milliseconds and a fresh random ID.
enum { PS4_MDNS_PACKET_MAX = 4096, PS4_MDNS_TRANSACTION_MS = 5000,
       PS4_MDNS_RECORD_MAX = 32 };

typedef struct {
    int fd;
    struct in_addr address, netmask;
    Ps4MdnsQuery query;
} Ps4MdnsTransport;

static inline void ps4_mdns_transport_init(Ps4MdnsTransport *io)
{
    memset(io, 0, sizeof(*io));
    io->fd = -1;
}

static inline int ps4_mdns_transport_close(Ps4MdnsTransport *io)
{
    if (!io) return EINVAL;
    if (io->fd < 0) return 0;
    int fd = io->fd;
    ps4_mdns_transport_init(io);
    // Never retry close on an uncertain descriptor; report the original error.
    return close(fd) == 0 ? 0 : (errno ? errno : EIO);
}

static inline int ps4_mdns_transport_address(struct in_addr ip, struct in_addr mask)
{
    uint32_t value = ntohl(ip.s_addr), netmask = ntohl(mask.s_addr);
    uint32_t hostmask = ~netmask;
    if (!netmask || (hostmask & (hostmask + 1U)) ||
        (value >> 24) == 0 || (value >> 24) == 127 || (value >> 24) >= 224) return 0;
    if (hostmask > 1 && (!(value & hostmask) || (value & hostmask) == hostmask)) return 0;
    return 1;
}

// A response is untrusted discovery data, not authentication or a trusted
// endpoint. Require the selected subnet and standard responder source port.
static inline int ps4_mdns_transport_peer(const Ps4MdnsTransport *io,
                                          const struct sockaddr_in *peer)
{
    return io && peer && peer->sin_family == AF_INET &&
        ntohs(peer->sin_port) == 5353 &&
        ps4_mdns_transport_address(peer->sin_addr, io->netmask) &&
        (peer->sin_addr.s_addr & io->netmask.s_addr) ==
        (io->address.s_addr & io->netmask.s_addr);
}

static inline void ps4_mdns_transport_sockaddr(struct sockaddr_in *out,
                                              struct in_addr address, uint16_t port)
{
    memset(out, 0, sizeof(*out));
#ifdef __ORBIS__
    out->sin_len = sizeof(*out);
#endif
    out->sin_family = AF_INET;
    out->sin_addr = address;
    out->sin_port = htons(port);
}

// Positive errno on failure; no active socket or modified output on failure.
// The caller explicitly supplies the active IPv4 interface and netmask.
static inline int ps4_mdns_transport_open(Ps4MdnsTransport *io,
                                         struct in_addr address, struct in_addr netmask,
                                         const Ps4MdnsQuery *query, uint64_t now)
{
    if (!io || io->fd != -1 || !query || !query->id ||
        !ps4_mdns_transport_address(address, netmask) ||
        ps4_mdns_state(query, now) != PS4_MDNS_OK ||
        query->deadline_ms - now > PS4_MDNS_TRANSACTION_MS) return EINVAL;
    uint8_t bytes[271];
    size_t written = 0;
    if (ps4_mdns_encode(query, now, bytes, sizeof(bytes), &written) != PS4_MDNS_OK)
        return EINVAL;
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) return errno ? errno : EIO;
    int error = 0;
    struct sockaddr_in local, destination;
    socklen_t local_len = sizeof(local);
    ps4_mdns_transport_sockaddr(&local, address, 0);
    struct in_addr group;
    group.s_addr = htonl(UINT32_C(0xe00000fb));
    ps4_mdns_transport_sockaddr(&destination, group, 5353);
    unsigned char ttl = 255;
#ifdef __ORBIS__
    if (ps4_kit_socket_request_nonblocking(fd, 1) != 0) error = errno ? errno : EIO;
#else
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) error = errno ? errno : EIO;
#endif
    if (!error && (setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &address, sizeof(address)) ||
                   setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl)) ||
                   bind(fd, (const struct sockaddr *)&local, sizeof(local)) ||
                   getsockname(fd, (struct sockaddr *)&local, &local_len)))
        error = errno ? errno : EIO;
    if (!error && (local_len != sizeof(local) || local.sin_family != AF_INET ||
                   local.sin_addr.s_addr != address.s_addr || !local.sin_port ||
                   ntohs(local.sin_port) == 5353))
        error = EIO;
    if (!error) {
        ssize_t sent = sendto(fd, bytes, written, 0, (const struct sockaddr *)&destination,
                              sizeof(destination));
        if (sent != (ssize_t)written) error = sent < 0 && errno ? errno : EIO;
    }
    if (error) {
        if (close(fd) != 0) return EIO; // cleanup uncertainty is explicit
        return error;
    }
    io->fd = fd;
    io->address = address;
    io->netmask = netmask;
    io->query = *query;
    return 0;
}

// Nonblocking read of at most one datagram per call. EAGAIN means no data.
// Invalid/wrong-query datagrams have status != OK and count=0. The output
// records borrow the caller's packet buffer until the next receive.
static inline int ps4_mdns_transport_receive(Ps4MdnsTransport *io, uint64_t now,
                                             uint8_t packet[PS4_MDNS_PACKET_MAX + 1],
                                             Ps4MdnsRecord *records, size_t capacity,
                                             size_t *count, Ps4MdnsStatus *status)
{
    if (!count || !status) return EINVAL;
    *count = 0;
    *status = PS4_MDNS_INVALID;
    if (!io || io->fd < 0 || !packet || !records ||
        !capacity || capacity > PS4_MDNS_RECORD_MAX) return EINVAL;
    *status = ps4_mdns_state(&io->query, now);
    if (*status != PS4_MDNS_OK) return 0;
    struct sockaddr_in peer;
    memset(&peer, 0, sizeof(peer));
    socklen_t peer_len = sizeof(peer);
    ssize_t received = recvfrom(io->fd, packet, PS4_MDNS_PACKET_MAX + 1, 0,
                                (struct sockaddr *)&peer, &peer_len);
    if (received < 0) {
        *status = PS4_MDNS_EMPTY;
        return errno ? errno : EIO;
    }
    if ((size_t)received > PS4_MDNS_PACKET_MAX) {
        *status = PS4_MDNS_TRUNCATED;
        return 0;
    }
    if (peer_len != sizeof(peer) || !ps4_mdns_transport_peer(io, &peer)) {
        *status = PS4_MDNS_MISMATCH;
        return 0;
    }
    *status = ps4_mdns_decode(&io->query, now, packet, (size_t)received,
                             records, capacity, count);
    return 0;
}
