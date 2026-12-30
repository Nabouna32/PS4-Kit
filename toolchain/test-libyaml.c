// SPDX-License-Identifier: MIT
#include <yaml.h>
#include <assert.h>
#include <string.h>

static void check_document(yaml_document_t *document)
{
    yaml_node_t *root = yaml_document_get_root_node(document);
    assert(root && root->type == YAML_MAPPING_NODE);
    assert(root->data.mapping.pairs.top - root->data.mapping.pairs.start == 1);
    yaml_node_pair_t pair = root->data.mapping.pairs.start[0];
    yaml_node_t *key = yaml_document_get_node(document, pair.key);
    yaml_node_t *value = yaml_document_get_node(document, pair.value);
    assert(key && value && key->type == YAML_SCALAR_NODE && value->type == YAML_SCALAR_NODE);
    assert(key->data.scalar.length == 4 && !memcmp(key->data.scalar.value, "name", 4));
    assert(value->data.scalar.length == 5 && !memcmp(value->data.scalar.value, "Orbis", 5));
}

static int scan(const unsigned char *data, size_t length)
{
    yaml_parser_t parser;
    assert(yaml_parser_initialize(&parser));
    yaml_parser_set_input_string(&parser, data, length);
    int ok = 0;
    for (;;) {
        yaml_token_t token;
        if (!yaml_parser_scan(&parser, &token)) {
            assert(parser.error != YAML_NO_ERROR);
            break;
        }
        int end = token.type == YAML_STREAM_END_TOKEN;
        yaml_token_delete(&token);
        if (end) { ok = 1; break; }
    }
    yaml_parser_delete(&parser);
    return ok;
}

int main(void)
{
    int major, minor, patch;
    yaml_get_version(&major, &minor, &patch);
    assert(major == 0 && minor == 2 && patch == 7);
    const unsigned char input[] = "name: Orbis\n";
    yaml_parser_t parser;
    yaml_document_t document;
    assert(yaml_parser_initialize(&parser));
    yaml_parser_set_input_string(&parser, input, sizeof(input)-1);
    assert(yaml_parser_load(&parser, &document));
    check_document(&document);
    yaml_parser_delete(&parser);

    unsigned char output[256];
    size_t written = 0;
    yaml_emitter_t emitter;
    assert(yaml_emitter_initialize(&emitter));
    yaml_emitter_set_output_string(&emitter, output, sizeof(output), &written);
    assert(yaml_emitter_open(&emitter));
    // dump takes ownership of document.
    assert(yaml_emitter_dump(&emitter, &document));
    assert(yaml_emitter_close(&emitter));
    yaml_emitter_delete(&emitter);
    assert(written > 0 && written < sizeof(output));

    assert(yaml_parser_initialize(&parser));
    yaml_parser_set_input_string(&parser, output, written);
    assert(yaml_parser_load(&parser, &document));
    check_document(&document);
    yaml_document_delete(&document);
    yaml_parser_delete(&parser);

    const unsigned char invalid[] = "[1, 2";
    assert(yaml_parser_initialize(&parser));
    yaml_parser_set_input_string(&parser, invalid, sizeof(invalid)-1);
    assert(!yaml_parser_load(&parser, &document) && parser.error != YAML_NO_ERROR);
    yaml_parser_delete(&parser);

    assert(yaml_get_max_nest_level() == 1000);
    unsigned char deep[2400];
    memset(deep, '[', 1200);
    memset(deep + 1200, ']', 1200);
    assert(!scan(deep, sizeof(deep)));
    yaml_set_max_nest_level(8);
    assert(yaml_get_max_nest_level() == 8);
    unsigned char short_nested[20];
    memset(short_nested, '[', 10);
    memset(short_nested + 10, ']', 10);
    assert(!scan(short_nested, sizeof(short_nested)));
    const unsigned char valid[] = "[[x]]";
    assert(scan(valid, sizeof(valid)-1));
    yaml_set_max_nest_level(1000);
    return 0;
}
