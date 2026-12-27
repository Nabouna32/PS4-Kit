/* SPDX-License-Identifier: MIT */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include <expat.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef PS4KIT_TEST_ENTROPY_FAILURE
static int fail_entropy;
#ifdef __cplusplus
extern "C" {
#endif
int __real_getentropy(void *, size_t);
int __wrap_getentropy(void *buffer, size_t count)
{
    if (fail_entropy) {
        errno = EIO;
        return -1;
    }
    return __real_getentropy(buffer, count);
}
#ifdef __cplusplus
}
#endif
#endif

struct events {
    XML_Parser parser;
    int starts, ends, stopped, external;
    char data[32];
    size_t count;
};

static void XMLCALL start(void *opaque, const XML_Char *name, const XML_Char **attrs)
{
    struct events *e = (struct events *)opaque;
    (void)attrs;
    if (strcmp(name, "urn:test|r") == 0) ++e->starts;
    if (!e->stopped) e->stopped = XML_StopParser(e->parser, XML_TRUE) == XML_STATUS_OK;
}
static void XMLCALL end(void *opaque, const XML_Char *name)
{
    struct events *e = (struct events *)opaque;
    if (strcmp(name, "urn:test|r") == 0) ++e->ends;
}
static void XMLCALL text(void *opaque, const XML_Char *data, int count)
{
    struct events *e = (struct events *)opaque;
    if (count < 0 || (size_t)count > sizeof(e->data) - e->count)
        return;
    memcpy(e->data + e->count, data, (size_t)count);
    e->count += (size_t)count;
}
static int XMLCALL reject_external(XML_Parser parser, const XML_Char *context,
    const XML_Char *base, const XML_Char *system_id, const XML_Char *public_id)
{
    struct events *e = (struct events *)XML_GetUserData(parser);
    (void)context; (void)base; (void)public_id;
    if (system_id && strcmp(system_id, "urn:ps4kit:blocked") == 0) ++e->external;
    return XML_STATUS_ERROR; /* Aucune ouverture de fichier ni requête réseau. */
}

static int incremental(void)
{
    XML_Parser parser = XML_ParserCreateNS(NULL, '|');
    struct events e;
    uint64_t limit = 0;
    double factor = 0;
    const char opening[] = "<n:r xmlns:n='urn:test'>";
    int ok = 0;
    void *buffer;
    if (!parser) return 0;
    memset(&e, 0, sizeof(e)); e.parser = parser;
    XML_SetUserData(parser, &e);
    XML_SetElementHandler(parser, start, end);
    XML_SetCharacterDataHandler(parser, text);
    if (!XML_SetReparseDeferralEnabled(parser, XML_TRUE) ||
        !XML_SetAllocTrackerActivationThreshold(parser, 65536) ||
        !XML_SetAllocTrackerMaximumAmplification(parser, 20.0f) ||
        XML_GetPropertyUInt64(parser, XML_PROP_ALLOC_TRACKER_ACTIVATION_THRESHOLD, &limit) != XML_PROP_ERROR_NONE ||
        XML_GetPropertyDouble(parser, XML_PROP_ALLOC_TRACKER_MAXIMUM_AMPLIFICATION, &factor) != XML_PROP_ERROR_NONE ||
        limit != 65536 || factor != 20.0)
        goto done;
    if (XML_Parse(parser, opening, sizeof(opening) - 1, XML_FALSE) != XML_STATUS_SUSPENDED ||
        XML_ResumeParser(parser) != XML_STATUS_OK ||
        XML_Parse(parser, "\xc3", 1, XML_FALSE) != XML_STATUS_OK)
        goto done;
    buffer = XML_GetBuffer(parser, 1);
    if (!buffer) goto done;
    memcpy(buffer, "\xa9", 1);
    if (XML_ParseBuffer(parser, 1, XML_FALSE) != XML_STATUS_OK ||
        XML_Parse(parser, "</n:r>", 6, XML_TRUE) != XML_STATUS_OK)
        goto done;
    ok = e.starts == 1 && e.ends == 1 && e.stopped && e.count == 2 &&
         memcmp(e.data, "\xc3\xa9", 2) == 0;
done:
    XML_ParserFree(parser);
    return ok;
}

static int expect_error(const char *doc, enum XML_Error expected)
{
    XML_Parser p = XML_ParserCreate(NULL);
    if (!p) return 0;
    int ok = XML_Parse(p, doc, (int)strlen(doc), XML_TRUE) == XML_STATUS_ERROR &&
             XML_GetErrorCode(p) == expected;
    XML_ParserFree(p);
    return ok;
}

static int entities(void)
{
    static const char internal[] = "<!DOCTYPE r [<!ENTITY x 'ok'>]><r>&x;</r>";
    static const char external[] = "<!DOCTYPE r [<!ENTITY x SYSTEM 'urn:ps4kit:blocked'>]><r>&x;</r>";
    static const char expanded[] = "<!DOCTYPE r ["
        "<!ENTITY a 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'>"
        "<!ENTITY b '&a;&a;&a;&a;&a;&a;&a;&a;&a;&a;'>"
        "<!ENTITY c '&b;&b;&b;&b;&b;&b;&b;&b;&b;&b;'>]><r>&c;</r>";
    struct events e;
    memset(&e, 0, sizeof(e));
    XML_Parser p = XML_ParserCreate(NULL);
    if (!p) return 0;
    XML_SetUserData(p, &e);
    XML_SetCharacterDataHandler(p, text);
    int ok = XML_SetParamEntityParsing(p, XML_PARAM_ENTITY_PARSING_NEVER) &&
        XML_Parse(p, internal, sizeof(internal)-1, XML_TRUE) == XML_STATUS_OK &&
        e.count == 2 && memcmp(e.data, "ok", 2) == 0;
    XML_ParserFree(p);
    if (!ok) return 0;
    p = XML_ParserCreate(NULL);
    if (!p) return 0;
    XML_SetUserData(p, &e);
    XML_SetExternalEntityRefHandler(p, reject_external);
    ok = XML_SetParamEntityParsing(p, XML_PARAM_ENTITY_PARSING_NEVER) &&
        XML_Parse(p, external, sizeof(external)-1, XML_TRUE) == XML_STATUS_ERROR &&
        XML_GetErrorCode(p) == XML_ERROR_EXTERNAL_ENTITY_HANDLING && e.external == 1;
    XML_ParserFree(p);
    if (!ok) return 0;
    p = XML_ParserCreate(NULL);
    if (!p) return 0;
    ok = XML_SetBillionLaughsAttackProtectionMaximumAmplification(p, 2.0f) &&
        XML_SetBillionLaughsAttackProtectionActivationThreshold(p, 128) &&
        XML_Parse(p, expanded, sizeof(expanded)-1, XML_TRUE) == XML_STATUS_ERROR &&
        XML_GetErrorCode(p) == XML_ERROR_AMPLIFICATION_LIMIT_BREACH;
    XML_ParserFree(p);
    return ok;
}

static int entropy(void)
{
    uint8_t seed[16];
#ifdef PS4KIT_TEST_ENTROPY_FAILURE
    XML_Parser p = XML_ParserCreate(NULL);
    if (!p) return 0;
    fail_entropy = 1; errno = 0;
    int failed = XML_Parse(p, "<r/>", 4, XML_TRUE) == XML_STATUS_ERROR &&
        XML_GetErrorCode(p) == XML_ERROR_UNEXPECTED_STATE && errno == EIO;
    fail_entropy = 0;
    XML_ParserFree(p);
    if (!failed) return 0;
    p = XML_ParserCreate(NULL);
    if (!p) return 0;
    void *buffer = XML_GetBuffer(p, 4);
    if (!buffer) { XML_ParserFree(p); return 0; }
    memcpy(buffer, "<r/>", 4);
    fail_entropy = 1; errno = 0;
    failed = XML_ParseBuffer(p, 4, XML_TRUE) == XML_STATUS_ERROR &&
        XML_GetErrorCode(p) == XML_ERROR_UNEXPECTED_STATE && errno == EIO;
    fail_entropy = 0;
    XML_ParserFree(p);
    if (!failed) return 0;
#else
    XML_Parser p;
#endif
    /* Sel explicitement fourni par la vraie entropie système, jamais constant. */
    if (getentropy(seed, sizeof(seed)) != 0) return 0;
    p = XML_ParserCreate(NULL);
    if (!p) return 0;
    int ok = XML_SetHashSalt16Bytes(p, seed);
    memset(seed, 0, sizeof(seed));
#ifdef PS4KIT_TEST_ENTROPY_FAILURE
    fail_entropy = 1;
#endif
    ok = ok && XML_Parse(p, "<r/>", 4, XML_TRUE) == XML_STATUS_OK;
#ifdef PS4KIT_TEST_ENTROPY_FAILURE
    fail_entropy = 0;
#endif
    XML_ParserFree(p);
    return ok;
}

static int refuse_alloc;
static void *test_malloc(size_t count) { return refuse_alloc ? NULL : malloc(count); }
static void *test_realloc(void *ptr, size_t count) { return refuse_alloc ? NULL : realloc(ptr, count); }

static int allocation(void)
{
    XML_Memory_Handling_Suite suite = {test_malloc, test_realloc, free};
    XML_Parser parser = XML_ParserCreate_MM(NULL, &suite, NULL);
    if (!parser) return 0;
    refuse_alloc = 1;
    int ok = XML_GetBuffer(parser, 65536) == NULL &&
             XML_GetErrorCode(parser) == XML_ERROR_NO_MEMORY;
    refuse_alloc = 0;
    XML_ParserFree(parser);
    return ok;
}

int main(void)
{
    XML_Expat_Version v = XML_ExpatVersionInfo();
    if (v.major != 2 || v.minor != 11 || v.micro != 0) return 1;
    if (!incremental()) return 2;
    if (!expect_error("<a><b></a>", XML_ERROR_TAG_MISMATCH) ||
        !expect_error("<r>\xc0\x80</r>", XML_ERROR_INVALID_TOKEN)) return 3;
    if (!entities()) return 4;
    if (!entropy()) return 5;
    if (!allocation()) return 6;
    puts("PASS Expat 2.11.0 : XML incrémental, Unicode/NS, reprise, refus ressources et entropie");
    return 0;
}
