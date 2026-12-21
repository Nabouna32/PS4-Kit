// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// RFC 6762 §5.1 et §6.7. Requête ponctuelle, sans socket ni publication.
enum {
    PS4_MDNS_A = 1, PS4_MDNS_PTR = 12, PS4_MDNS_TXT = 16,
    PS4_MDNS_AAAA = 28, PS4_MDNS_SRV = 33
};
typedef enum {
    PS4_MDNS_OK, PS4_MDNS_INVALID, PS4_MDNS_MISMATCH, PS4_MDNS_TRUNCATED,
    PS4_MDNS_CANCELLED, PS4_MDNS_EXPIRED, PS4_MDNS_FULL, PS4_MDNS_EMPTY
} Ps4MdnsStatus;

// Noms DNS non compressés, avec longueurs et zéro terminal. Les points dans
// un libellé d’instance restent distincts des séparateurs.
typedef struct {
    uint8_t bytes[255];
    size_t size;
} Ps4MdnsName;

typedef struct {
    Ps4MdnsName name;
    uint64_t deadline_ms;
    uint16_t id, type;
    int cancelled;
} Ps4MdnsQuery;

typedef struct {
    Ps4MdnsName target;
    uint16_t priority, weight, port;
    const uint8_t *data; // TXT ou adresse, emprunté au paquet
    size_t size;
    uint64_t expires_ms;
    int withdrawn;
} Ps4MdnsRecord;

static inline uint16_t ps4_mdns_u16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

static inline int ps4_mdns_read_name(const uint8_t *p, size_t n, size_t *at, Ps4MdnsName *out)
{
    size_t pos = *at, end = 0, jumps = 0;
    out->size = 0;
    while (pos < n) {
        uint8_t len = p[pos++];
        if ((len & 0xc0) == 0xc0) {
            if (pos == n || ++jumps > 32) return 0;
            size_t offset = ((len & 63u) << 8) | p[pos++];
            if (offset < 12 || offset >= pos - 2) return 0;
            if (!end) end = pos;
            pos = offset;
            continue;
        }
        if (len > 63 || len > n - pos || out->size + 1 + len > sizeof(out->bytes))
            return 0;
        out->bytes[out->size++] = len;
        if (!len) {
            *at = end ? end : pos;
            return 1;
        }
        memcpy(out->bytes + out->size, p + pos, len);
        out->size += len;
        pos += len;
    }
    return 0;
}

static inline int ps4_mdns_equal(const Ps4MdnsName *a, const Ps4MdnsName *b)
{
    if (a->size != b->size || a->size > sizeof(a->bytes)) return 0;
    for (size_t i = 0; i < a->size; ++i) {
        unsigned x = a->bytes[i], y = b->bytes[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return 1;
}

static inline Ps4MdnsStatus ps4_mdns_state(const Ps4MdnsQuery *q, uint64_t now)
{
    if (!q) return PS4_MDNS_INVALID;
    if (q->cancelled) return PS4_MDNS_CANCELLED;
    if (now >= q->deadline_ms) return PS4_MDNS_EXPIRED;
    switch (q->type) {
    case PS4_MDNS_PTR: case PS4_MDNS_SRV: case PS4_MDNS_TXT:
    case PS4_MDNS_A: case PS4_MDNS_AAAA: break;
    default: return PS4_MDNS_INVALID;
    }
    size_t i = 0;
    while (i < q->name.size && q->name.size <= sizeof(q->name.bytes)) {
        uint8_t len = q->name.bytes[i++];
        if (!len) return i == q->name.size && i > 1 ? PS4_MDNS_OK : PS4_MDNS_INVALID;
        if (len > 63) break;
        i += len;
    }
    return PS4_MDNS_INVALID;
}

static inline Ps4MdnsStatus ps4_mdns_encode(const Ps4MdnsQuery *q, uint64_t now,
                                             uint8_t *p, size_t capacity, size_t *written)
{
    if (!written || !p) return PS4_MDNS_INVALID;
    *written = 0;
    Ps4MdnsStatus status = ps4_mdns_state(q, now);
    if (status != PS4_MDNS_OK) return status;
    size_t end = 12 + q->name.size;
    if (capacity < end + 4) return PS4_MDNS_FULL;
    memset(p, 0, end + 4);
    p[0] = (uint8_t)(q->id >> 8);
    p[1] = (uint8_t)q->id;
    p[5] = 1;
    memcpy(p + 12, q->name.bytes, q->name.size);
    p[end + 1] = (uint8_t)q->type;
    p[end + 3] = 1;
    *written = end + 4;
    return PS4_MDNS_OK;
}

static inline int ps4_mdns_payload(uint16_t type, const uint8_t *p, size_t start,
                                   size_t end, Ps4MdnsRecord *r)
{
    size_t len = end - start;
    if (type == PS4_MDNS_PTR || type == PS4_MDNS_SRV) {
        if (type == PS4_MDNS_SRV) {
            if (len < 7) return 0;
            r->priority = ps4_mdns_u16(p + start);
            r->weight = ps4_mdns_u16(p + start + 2);
            r->port = ps4_mdns_u16(p + start + 4);
            start += 6;
        }
        return ps4_mdns_read_name(p, end, &start, &r->target) && start == end;
    }
    if (!len || (type == PS4_MDNS_A && len != 4) ||
        (type == PS4_MDNS_AAAA && len != 16)) return 0;
    if (type == PS4_MDNS_TXT) {
        size_t pos = start;
        while (pos < end) {
            size_t size = p[pos++];
            if (size > end - pos) return 0;
            pos += size;
        }
    }
    r->data = p + start;
    r->size = len;
    return 1;
}

// Seules les réponses directes à la question sont livrées. Sur erreur count reste nul.
static inline Ps4MdnsStatus ps4_mdns_decode(const Ps4MdnsQuery *q, uint64_t now,
                                             const uint8_t *p, size_t n,
                                             Ps4MdnsRecord *out, size_t capacity, size_t *count)
{
    if (!count) return PS4_MDNS_INVALID;
    *count = 0;
    Ps4MdnsStatus status = ps4_mdns_state(q, now);
    if (status != PS4_MDNS_OK) return status;
    if (!p || !out || n > 65535) return PS4_MDNS_INVALID;
    if (n < 12) return PS4_MDNS_TRUNCATED;
    if (ps4_mdns_u16(p) != q->id || !(p[2] & 128) || (p[2] & 0x78) ||
        ps4_mdns_u16(p + 4) != 1) return PS4_MDNS_MISMATCH;
    if (p[2] & 2) return PS4_MDNS_TRUNCATED;
    if (p[3] & 15) return PS4_MDNS_INVALID;
    size_t pos = 12, found = 0;
    Ps4MdnsName owner;
    if (!ps4_mdns_read_name(p, n, &pos, &owner) || n - pos < 4)
        return PS4_MDNS_INVALID;
    if (!ps4_mdns_equal(&owner, &q->name) || ps4_mdns_u16(p + pos) != q->type ||
        ps4_mdns_u16(p + pos + 2) != 1) return PS4_MDNS_MISMATCH;
    pos += 4;
    size_t answers = ps4_mdns_u16(p + 6);
    size_t total = answers + ps4_mdns_u16(p + 8) + ps4_mdns_u16(p + 10);
    for (size_t i = 0; i < total; ++i) {
        if (!ps4_mdns_read_name(p, n, &pos, &owner) || n - pos < 10)
            return PS4_MDNS_INVALID;
        uint16_t type = ps4_mdns_u16(p + pos), cls = ps4_mdns_u16(p + pos + 2);
        uint32_t ttl = ((uint32_t)ps4_mdns_u16(p + pos + 4) << 16) | ps4_mdns_u16(p + pos + 6);
        size_t len = ps4_mdns_u16(p + pos + 8);
        pos += 10;
        if (len > n - pos) return PS4_MDNS_TRUNCATED;
        if (i < answers && type == q->type && cls == 1 && ps4_mdns_equal(&owner, &q->name)) {
            if (found >= capacity) return PS4_MDNS_FULL;
            Ps4MdnsRecord *r = out + found++;
            memset(r, 0, sizeof(*r));
            r->withdrawn = ttl == 0;
            uint64_t ms = (ttl > 10 ? 10 : ttl) * 1000u;
            r->expires_ms = UINT64_MAX - now < ms ? UINT64_MAX : now + ms;
            if (!ps4_mdns_payload(type, p, pos, pos + len, r)) return PS4_MDNS_INVALID;
        }
        pos += len;
    }
    if (pos != n) return PS4_MDNS_INVALID;
    *count = found;
    return found ? PS4_MDNS_OK : PS4_MDNS_EMPTY;
}
