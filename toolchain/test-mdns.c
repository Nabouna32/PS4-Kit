// SPDX-License-Identifier: MIT
#include <ps4-kit/mdns.h>
#include <assert.h>

static void check(uint16_t type, const uint8_t *payload, size_t len)
{
    Ps4MdnsQuery q = {.name = {{1,'x',5,'l','o','c','a','l',0},9},
                      .deadline_ms = 500, .id = 0x1234, .type = type};
    uint8_t buf[512];
    size_t n, count;
    Ps4MdnsRecord r;
    assert(ps4_mdns_encode(&q, 0, buf, 8, &n) == PS4_MDNS_FULL);
    assert(ps4_mdns_encode(&q, 0, buf, sizeof(buf), &n) == PS4_MDNS_OK);
    assert(n == 25 && buf[5] == 1 && buf[22] == type && buf[24] == 1);
    buf[2] = 0x84;
    buf[7] = 1;
    const uint8_t rr[] = {192,12,0,(uint8_t)type,0,1,0,0,0,120,0,(uint8_t)len};
    memcpy(buf + n, rr, sizeof(rr));
    memcpy(buf + n + sizeof(rr), payload, len);
    n += sizeof(rr) + len;
#define READ(size) ps4_mdns_decode(&q, 12, buf, size, &r, 1, &count)
    for (size_t i = 0; i < n; ++i) assert(READ(i) != PS4_MDNS_OK && !count);
    assert(READ(n) == PS4_MDNS_OK && count == 1 && r.expires_ms == 10012);
    if (type == PS4_MDNS_SRV) assert(r.port == 7000 && r.target.size == 9);
    else if (type == PS4_MDNS_PTR) assert(r.target.size == 11);
    else assert(r.size == len && !memcmp(r.data, payload, len));
    buf[34] = 0;
    assert(READ(n) == PS4_MDNS_OK && r.withdrawn && r.expires_ms == 12);
    buf[2] |= 2;
    assert(READ(n) == PS4_MDNS_TRUNCATED && !count);
    buf[2] = 0x84;
    buf[0]++;
    assert(READ(n) == PS4_MDNS_MISMATCH);
    buf[0]--;
    buf[26] = 25;
    assert(READ(n) == PS4_MDNS_INVALID);
    buf[26] = 12;
    if (type == PS4_MDNS_TXT) {
        buf[37] = 255;
        assert(READ(n) == PS4_MDNS_INVALID);
    }
    q.deadline_ms = 12;
    assert(READ(n) == PS4_MDNS_EXPIRED);
    q.cancelled = 1;
    assert(READ(n) == PS4_MDNS_CANCELLED && !count);
}

#ifndef __ORBIS__
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

static int endpoint(struct sockaddr_in *address)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    assert(fd >= 0);
    address->sin_family = AF_INET;
    address->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    assert(bind(fd, (struct sockaddr *)address, sizeof(*address)) == 0);
    socklen_t len = sizeof(*address);
    assert(getsockname(fd, (struct sockaddr *)address, &len) == 0);
    assert(address->sin_port && ntohs(address->sin_port) != 5353);
    return fd;
}

static void loopback(void)
{
    struct sockaddr_in local = {0}, server = {0}, peer = {0};
    int a = endpoint(&local), b = endpoint(&server);
    Ps4MdnsQuery q = {.name = {{1,'x',5,'l','o','c','a','l',0},9},
                      .deadline_ms = 50, .id = 32, .type = PS4_MDNS_A};
    uint8_t bytes[128];
    size_t n, count;
    assert(ps4_mdns_encode(&q, 0, bytes, sizeof(bytes), &n) == PS4_MDNS_OK);
    assert(sendto(a, bytes, n, 0, (struct sockaddr *)&server, sizeof(server)) == (ssize_t)n);
    socklen_t len = sizeof(peer);
    assert(recvfrom(b, bytes, sizeof(bytes), 0, (struct sockaddr *)&peer, &len) == (ssize_t)n);
    assert(peer.sin_port == local.sin_port && peer.sin_addr.s_addr == local.sin_addr.s_addr);
    bytes[2] = 0x84;
    bytes[7] = 1;
    const uint8_t rr[] = {192,12,0,1,0,1,0,0,0,3,0,4,127,0,0,1};
    memcpy(bytes + n, rr, sizeof(rr));
    n += sizeof(rr);
    assert(sendto(b, bytes, n, 0, (struct sockaddr *)&peer, len) == (ssize_t)n);
    assert(recvfrom(a, bytes, sizeof(bytes), 0, (struct sockaddr *)&peer, &len) == (ssize_t)n);
    assert(peer.sin_port == server.sin_port && peer.sin_addr.s_addr == server.sin_addr.s_addr);
    Ps4MdnsRecord result;
    assert(ps4_mdns_decode(&q, 1, bytes, n, &result, 1, &count) == PS4_MDNS_OK);
    assert(count == 1 && result.size == 4 && !memcmp(result.data, rr + 12, 4));
    assert(close(a) == 0 && close(b) == 0);
}
#endif

int main(void)
{
#ifndef __ORBIS__
    loopback();
#endif
    const uint8_t ptr[] = {1,'a',192,12}, srv[] = {0,0,0,0,27,88,192,12};
    const uint8_t txt[] = {3,'k','=','v'}, ip[16] = {127,0,0,1};
    check(PS4_MDNS_PTR, ptr, sizeof(ptr));
    check(PS4_MDNS_SRV, srv, sizeof(srv));
    check(PS4_MDNS_TXT, txt, sizeof(txt));
    check(PS4_MDNS_A, ip, 4);
    check(PS4_MDNS_AAAA, ip, 16);
    return 0;
}
