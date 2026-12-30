// SPDX-License-Identifier: MIT
#include <ps4-kit/firmware.h>
#include <assert.h>
#include <stdio.h>

typedef struct {
    uint32_t version;
    char label[PS4_KIT_FIRMWARE_LABEL_SIZE];
    int rc;
    unsigned calls;
} Fixture;

static int read_info(void *context, uint32_t *version,
                     char label[PS4_KIT_FIRMWARE_LABEL_SIZE])
{
    Fixture *fixture = (Fixture *)context;
    ++fixture->calls;
    *version = fixture->version;
    memcpy(label, fixture->label, PS4_KIT_FIRMWARE_LABEL_SIZE);
    return fixture->rc;
}

// Ce fournisseur écrit exactement n octets, sans compléter le tampon.
static int read_partial(void *context, uint32_t *version,
                        char label[PS4_KIT_FIRMWARE_LABEL_SIZE])
{
    const size_t n = *(const size_t *)context;
    *version = 0x11008001u;
    memcpy(label, "11.008", n);
    return 0;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
#ifdef __ORBIS__
    // Reachable target-only branch proves the real provider links.
    if (argc == 2) {
        Ps4KitFirmwareInfo info; Ps4KitFirmwareStatus status;
        return ps4_kit_firmware_info(&info, &status);
    }
#endif
    Fixture f = {0x06720001u, " 6.720.001 ", 0, 0};
    Ps4KitFirmwareInfo info;
    Ps4KitFirmwareStatus status;
    memset(&info, 0xA5, sizeof(info));
    assert(!ps4_kit_firmware_info_with(read_info, &f, &info, &status));
    assert(f.calls == 1 && info.version == f.version && info.has_label);
    assert(!strcmp(info.label, "6.720.001"));
    assert(status.native_rc == 0 && status.validation_error == 0 && status.label_error == 0);
    const Ps4KitFirmwareInfo prior = info;
    f.rc = -17;
    assert(ps4_kit_firmware_info_with(read_info, &f, &info, &status) == EIO);
    assert(status.native_rc == -17 && !memcmp(&prior, &info, sizeof(info)));
    f.rc = 0; f.version = 0;
    assert(ps4_kit_firmware_info_with(read_info, &f, &info, &status) == EINVAL);
    assert(status.validation_error == EINVAL && !memcmp(&prior, &info, sizeof(info)));
    unsigned calls = f.calls;
    assert(ps4_kit_firmware_info_with(NULL, &f, &info, &status) == EINVAL);
    assert(ps4_kit_firmware_info_with(read_info, &f, NULL, &status) == EINVAL);
    assert(f.calls == calls);
    f.version = 0x11008001u;
    const char *invalid[] = {"","  ",".11","11.","11..008","11 008","11.008\n","11","unknown"};
    for (unsigned i = 0; i < sizeof(invalid)/sizeof(*invalid); ++i) {
        memset(f.label, 0, sizeof(f.label));
        strcpy(f.label, invalid[i]);
        assert(!ps4_kit_firmware_info_with(read_info, &f, &info, &status));
        assert(info.version == f.version && !info.has_label && status.label_error == EINVAL);
        for (unsigned j = 0; j < sizeof(info.label); ++j) assert(info.label[j] == 0);
    }
    memset(f.label, '7', sizeof(f.label));
    assert(!ps4_kit_firmware_info_with(read_info, &f, &info, &status));
    assert(!info.has_label && status.label_error == EINVAL);
    memset(f.label, 0, sizeof(f.label)); strcpy(f.label, "11.008.001");
    assert(!ps4_kit_firmware_info_with(read_info, &f, &info, NULL));
    assert(info.has_label && !strcmp(info.label, f.label));
    // Maximum terminated text, including in-place normalization.
    memset(f.label, '9', sizeof(f.label)); f.label[1] = '.'; f.label[27] = 0;
    assert(!ps4_kit_firmware_label(f.label, f.label));
    assert(strlen(f.label) == 27);
    memset(f.label, 0, sizeof(f.label)); strcpy(f.label, " 12.02 ");
    assert(!ps4_kit_firmware_label(f.label, f.label));
    assert(!strcmp(f.label, "12.02") && f.label[6] == 0);
    assert(ps4_kit_firmware_label(NULL, f.label) == EINVAL);
    assert(ps4_kit_firmware_label(f.label, NULL) == EINVAL);
    for (size_t n = 0; n <= sizeof("11.008"); ++n) {
        assert(!ps4_kit_firmware_info_with(read_partial, &n, &info, &status));
        assert(info.version == 0x11008001u);
        if (n == sizeof("11.008")) {
            assert(info.has_label && !strcmp(info.label, "11.008") && !status.label_error);
        } else {
            assert(!info.has_label && status.label_error == EINVAL);
            for (unsigned j = 0; j < sizeof(info.label); ++j) assert(info.label[j] == 0);
        }
    }
    puts("PASS firmware reported code, optional text, status, bounded parsing");
    return 0;
}
