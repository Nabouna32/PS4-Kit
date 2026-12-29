// SPDX-License-Identifier: MIT
#pragma once
#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#ifdef __ORBIS__
#include <orbis/NetCtl.h>
#endif

// Snapshot of the active IPv4 configuration, not an adapter inventory.
// The caller owns sceNetCtlInit/Term and any module lifecycle.
typedef enum { PS4_KIT_NET_IPV4, PS4_KIT_NET_MASK, PS4_KIT_NET_MAC } Ps4KitNetField;
typedef int (*Ps4KitNetRead)(void *context, Ps4KitNetField field, void *bytes, size_t size);

typedef struct {
    struct in_addr address, netmask, broadcast;
    unsigned prefix_length;
    int has_broadcast, has_mac;
    uint8_t mac[6];
} Ps4KitIPv4Snapshot;

typedef struct {
    int address_rc, netmask_rc, mac_rc; // source status, not errno
    int validation_error;             // positive portable errno if data invalid
} Ps4KitNetStatus;

static inline int ps4_kit_ipv4_parse(const char bytes[16], struct in_addr *out)
{
    char text[17] = {0};
    memcpy(text, bytes, 16);
    if (!memchr(bytes, 0, 16) || inet_pton(AF_INET, text, out) != 1)
        return EINVAL;
    return 0;
}

static inline int ps4_kit_mac_is_usable(const uint8_t mac[6])
{
    unsigned bits = 0;
    for (unsigned i = 0; i < 6; ++i) bits |= mac[i];
    return bits && !(mac[0] & 1);
}

// Return zero or a positive errno. Never overwrite the output on mandatory
// failure; raw provider errors are available separately. No logs or network I/O.
static inline int ps4_kit_ipv4_snapshot_with(Ps4KitNetRead read, void *context,
                                             Ps4KitIPv4Snapshot *out, Ps4KitNetStatus *status)
{
    Ps4KitNetStatus s = {0, 0, 0, 0};
    if (!read || !out) {
        s.validation_error = EINVAL;
        if (status) *status = s;
        return EINVAL;
    }
    char address[16] = {0}, mask[16] = {0};
    Ps4KitIPv4Snapshot value;
    memset(&value, 0, sizeof(value));
    s.address_rc = read(context, PS4_KIT_NET_IPV4, address, sizeof(address));
    s.netmask_rc = read(context, PS4_KIT_NET_MASK, mask, sizeof(mask));
    s.mac_rc = read(context, PS4_KIT_NET_MAC, value.mac, sizeof(value.mac));
    if (s.address_rc || s.netmask_rc) {
        if (status) *status = s;
        return EIO;
    }
    if (ps4_kit_ipv4_parse(address, &value.address) || ps4_kit_ipv4_parse(mask, &value.netmask)) {
        s.validation_error = EINVAL;
        if (status) *status = s;
        return EINVAL;
    }
    uint32_t ip = ntohl(value.address.s_addr), netmask = ntohl(value.netmask.s_addr);
    const uint32_t hostmask = ~netmask;
    // The complement of a contiguous netmask consists only of low-order ones.
    if (!netmask || (hostmask & (hostmask + 1U)) || (ip >> 24) == 0 ||
        (ip >> 24) == 127 || (ip >> 24) >= 224) {
        s.validation_error = EINVAL;
        if (status) *status = s;
        return EINVAL;
    }
    for (uint32_t m = netmask; m; m <<= 1) ++value.prefix_length;
    if (value.prefix_length < 31) {
        if (!(ip & hostmask) || (ip & hostmask) == hostmask) {
            s.validation_error = EINVAL;
            if (status) *status = s;
            return EINVAL;
        }
        value.broadcast.s_addr = htonl(ip | hostmask);
        value.has_broadcast = 1;
    }
    value.has_mac = !s.mac_rc && ps4_kit_mac_is_usable(value.mac);
    if (!value.has_mac) memset(value.mac, 0, sizeof(value.mac));
    if (status) *status = s;
    *out = value;
    return 0;
}

#ifdef __ORBIS__
static inline int ps4_kit_netctl_read(void *context, Ps4KitNetField field, void *out, size_t size)
{
    (void)context;
    OrbisNetCtlInfo value;
    memset(&value, 0, sizeof(value));
    int code;
    const void *bytes;
    size_t expected;
    switch (field) {
    case PS4_KIT_NET_IPV4: code = ORBIS_NET_CTL_INFO_IP_ADDRESS;
        bytes = value.ip_address; expected = sizeof(value.ip_address); break;
    case PS4_KIT_NET_MASK: code = ORBIS_NET_CTL_INFO_NETMASK;
        bytes = value.netmask; expected = sizeof(value.netmask); break;
    case PS4_KIT_NET_MAC: code = ORBIS_NET_CTL_INFO_ETHER_ADDR;
        bytes = value.ether_addr; expected = sizeof(value.ether_addr); break;
    default: return EINVAL;
    }
    if (!out || size != expected) return EINVAL;
    int rc = sceNetCtlGetInfo(code, &value);
    if (!rc) memcpy(out, bytes, size);
    return rc;
}

static inline int ps4_kit_ipv4_snapshot(Ps4KitIPv4Snapshot *out, Ps4KitNetStatus *status)
{
    return ps4_kit_ipv4_snapshot_with(ps4_kit_netctl_read, NULL, out, status);
}
#endif
