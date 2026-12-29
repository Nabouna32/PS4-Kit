// SPDX-License-Identifier: MIT
#include "ps4-kit/network_info.h"
#include <assert.h>
#include <stdio.h>
typedef struct {
    char ip[16], mask[16];
    uint8_t mac[6];
    int ip_rc, mask_rc, mac_rc;
} Fixture;
static int read_info(void *context, Ps4KitNetField field, void *out, size_t size)
{
    Fixture *f = (Fixture *)context;
    if (field == PS4_KIT_NET_IPV4) { assert(size == 16); memcpy(out, f->ip, size); return f->ip_rc; }
    if (field == PS4_KIT_NET_MASK) { assert(size == 16); memcpy(out, f->mask, size); return f->mask_rc; }
    assert(field == PS4_KIT_NET_MAC && size == 6);
    memcpy(out, f->mac, size); return f->mac_rc;
}
int main(int argc, char **argv)
{
    (void)argc; (void)argv;
#ifdef __ORBIS__
    // Reachable target-only branch ensures the actual native provider is linked.
    if (argc == 2) { Ps4KitIPv4Snapshot snapshot; Ps4KitNetStatus diagnostic;
        return ps4_kit_ipv4_snapshot(&snapshot, &diagnostic); }
#endif
    Fixture f = {"192.0.2.9", "255.255.255.0", {2,1,2,3,4,5}, 0,0,0};
    Ps4KitIPv4Snapshot out;
    Ps4KitNetStatus status;
    memset(&out, 0, sizeof(out));
    assert(!ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status));
    assert(out.prefix_length == 24 && out.has_broadcast && out.has_mac);
    assert(ntohl(out.broadcast.s_addr) == 0xc00002ff);
    Ps4KitIPv4Snapshot prior = out;
    f.ip_rc = -13;
    assert(ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status) == EIO);
    assert(status.address_rc == -13 && !memcmp(&prior, &out, sizeof(out)));
    f.ip_rc = 0;
    strcpy(f.mask, "255.0.255.0");
    assert(ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status) == EINVAL);
    assert(!memcmp(&prior, &out, sizeof(out)));
    strcpy(f.mask, "255.255.255.254");
    assert(!ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status));
    assert(out.prefix_length == 31 && !out.has_broadcast);
    f.mac_rc = -1;
    assert(!ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status) && !out.has_mac);
    assert(status.mac_rc == -1);
    f.mac_rc = 0; f.mac[0] = 1;
    assert(!ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status) && !out.has_mac);
    memset(f.ip, 'X', sizeof(f.ip));
    assert(ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status) == EINVAL);
    strcpy(f.ip, "224.1.1.1");
    assert(ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status) == EINVAL);
    strcpy(f.ip, "192.0.2.255"); strcpy(f.mask, "255.255.255.0");
    assert(ps4_kit_ipv4_snapshot_with(read_info, &f, &out, &status) == EINVAL);
    assert(ps4_kit_ipv4_snapshot_with(NULL, &f, &out, &status) == EINVAL);
    puts("PASS interface active, adresse/masque, broadcast, MAC facultative et erreurs natives");
    return 0;
}
