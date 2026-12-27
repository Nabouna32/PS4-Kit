/* SPDX-License-Identifier: MIT */
#include <p11-kit/p11-kit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { if (!(condition)) { const char *message = p11_kit_message(); fprintf(stderr, "failure line %d: %s (%s)\n", __LINE__, #condition, message ? message : "no diagnostic"); return 1; } } while (0)

static unsigned char anchor[8192], foreign_cert[8192];
static size_t read_fixture(const char *path, unsigned char *data, size_t capacity)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t size = fread(data, 1, capacity, f);
    int complete = feof(f) && !ferror(f);
    fclose(f);
    return complete ? size : 0;
}
static int count_cert(CK_FUNCTION_LIST *m, CK_SESSION_HANDLE session,
                      unsigned char *data, size_t length, int expected)
{
    CK_OBJECT_CLASS cls = CKO_CERTIFICATE;
    CK_BBOOL yes = CK_TRUE;
    CK_ATTRIBUTE query[] = {
        { CKA_CLASS, &cls, sizeof(cls) },
        { CKA_TRUSTED, &yes, sizeof(yes) },
        { CKA_VALUE, data, (CK_ULONG)length }
    };
    CK_OBJECT_HANDLE objects[2];
    CK_ULONG count = 0;
    CHECK(m->C_FindObjectsInit(session, query, 3) == CKR_OK);
    CHECK(m->C_FindObjects(session, objects, 2, &count) == CKR_OK);
    CHECK(m->C_FindObjectsFinal(session) == CKR_OK);
    CHECK(count == (CK_ULONG)expected);
    return 0;
}
int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--reject-config") == 0) {
        CK_FUNCTION_LIST **modules = p11_kit_modules_load_and_initialize(P11_KIT_MODULE_TRUSTED);
        CHECK(modules == NULL);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--not-trusted") == 0) {
        CK_FUNCTION_LIST **modules = p11_kit_modules_load_and_initialize(P11_KIT_MODULE_TRUSTED);
        CHECK(modules && !modules[0]);
        p11_kit_modules_release(modules);
        return 0;
    }
    const char *anchor_path, *foreign_path;
#ifdef __ORBIS__
    if (argc <= 1) {
        anchor_path = "/app0/ps4kit-proof/anchor.der";
        foreign_path = "/app0/ps4kit-proof/foreign.der";
    } else
#endif
    {
        if (argc != 3) return 2;
        anchor_path = argv[1];
        foreign_path = argv[2];
    }
    size_t anchor_len = read_fixture(anchor_path, anchor, sizeof(anchor));
    size_t foreign_len = read_fixture(foreign_path, foreign_cert, sizeof(foreign_cert));
    CHECK(anchor_len && foreign_len);
    CHECK(p11_kit_module_load("ps4kit:unknown", 0) == NULL);
    CHECK(p11_kit_message() && strstr(p11_kit_message(), "unknown static module"));
    CHECK(p11_kit_module_load("ps4kit:trust/extra", 0) == NULL);
    for (int pass = 0; pass < 2; ++pass) {
        CK_FUNCTION_LIST **modules = p11_kit_modules_load_and_initialize(P11_KIT_MODULE_TRUSTED);
        CHECK(modules && modules[0] && !modules[1]);
        CK_FUNCTION_LIST *m = modules[0];
        CHECK(p11_kit_module_get_flags(m) & P11_KIT_MODULE_TRUSTED);
        char *filename = p11_kit_module_get_filename(m);
        CHECK(filename && strcmp(filename, "ps4kit:trust") == 0);
        free(filename);

        CK_FUNCTION_LIST *second = p11_kit_module_load("ps4kit:trust", 0);
        CHECK(second && p11_kit_module_initialize(second) == CKR_OK);
        CHECK(p11_kit_module_finalize(second) == CKR_OK);
        p11_kit_module_release(second);

        CK_INFO info;
        CHECK(m->C_GetInfo(&info) == CKR_OK);
        CK_ULONG slots = 1;
        CK_SLOT_ID slot;
        CHECK(m->C_GetSlotList(CK_TRUE, &slot, &slots) == CKR_OK && slots == 1);
        CK_SESSION_HANDLE session;
        CHECK(m->C_OpenSession(slot, CKF_SERIAL_SESSION, NULL, NULL, &session) == CKR_OK);
        CHECK(!count_cert(m, session, anchor, anchor_len, 1));
        CHECK(!count_cert(m, session, foreign_cert, foreign_len, 0));
        CHECK(m->C_CloseSession(session) == CKR_OK);
        CHECK(p11_kit_modules_finalize(modules) == CKR_OK);
        p11_kit_modules_release(modules);
    }
    puts("static trust namespace, configured trust policy, anchor isolation, lifecycle: OK");
    return 0;
}
