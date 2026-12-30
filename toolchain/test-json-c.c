// SPDX-License-Identifier: MIT
#include <json-c/json.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>

int main(void)
{
    struct json_tokener *tok = json_tokener_new_ex(16);
    assert(tok);
    json_tokener_set_flags(tok, JSON_TOKENER_STRICT | JSON_TOKENER_VALIDATE_UTF8);
    const char *text = "{\"app\":{\"volume\":42,\"name\":\"Kit\"},\"large\":4294967296}";
    struct json_object *obj = json_tokener_parse_ex(tok, text, (int)strlen(text));
    assert(obj && json_tokener_get_error(tok) == json_tokener_success);
    struct json_object *field = NULL;
    assert(json_pointer_get(obj, "/app/volume", &field) == 0 && json_object_get_int(field) == 42);
    assert(json_object_object_get_ex(obj, "large", &field) && json_object_get_int64(field)==INT64_C(4294967296));
    assert(!json_object_object_get_ex(obj, "missing", &field));
    json_object_get(obj);
    assert(!json_object_put(obj));
    assert(json_object_put(obj));
    json_tokener_reset(tok);
    const char *bad = "{\"app\":]}";
    assert(json_tokener_parse_ex(tok, bad, (int)strlen(bad)) == NULL);
    assert(json_tokener_get_error(tok) != json_tokener_success);
    json_tokener_free(tok);
    return 0;
}
