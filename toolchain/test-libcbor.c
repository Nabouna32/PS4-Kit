/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <cbor.h>

int main(void) {
    // Carte contenant une chaîne et un entier, encodée indépendamment.
    const unsigned char expected[] = {0xa1, 0x61, 0x78, 0x18, 0x2a};
    struct cbor_load_result result;
    cbor_item_t *item = cbor_load(expected, sizeof(expected), &result);
    assert(item && result.error.code == CBOR_ERR_NONE && result.read == sizeof(expected));
    assert(cbor_isa_map(item) && cbor_map_size(item) == 1);
    struct cbor_pair *pair = cbor_map_handle(item);
    assert(cbor_isa_string(pair[0].key) && cbor_string_length(pair[0].key)==1);
    assert(cbor_string_handle(pair[0].key)[0]=='x' && cbor_get_int(pair[0].value)==42);
    unsigned char output[sizeof(expected)] = {0};
    assert(cbor_serialize(item, output, sizeof(output))==sizeof(expected));
    assert(memcmp(expected, output, sizeof(expected))==0);
    assert(cbor_serialize(item, output, 1)==0);
    cbor_item_t *copy = cbor_copy(item);
    assert(copy && copy != item);
    cbor_decref(&item);
    assert(cbor_get_int(cbor_map_handle(copy)[0].value)==42);
    cbor_decref(&copy);

    for (size_t size=0; size<sizeof(expected); ++size) {
        assert(cbor_load(expected, size, &result)==NULL);
        assert(result.error.code != CBOR_ERR_NONE);
    }
    const unsigned char oversized[] = {0x9b,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff};
    assert(cbor_load(oversized, sizeof(oversized), &result)==NULL);
    assert(result.error.code != CBOR_ERR_NONE);
    puts("CBOR: cartographie, sérialisation, copie, entrées invalides OK");
    return 0;
}
