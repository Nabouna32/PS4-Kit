// SPDX-License-Identifier: MIT
#include <libconfig.h>
#include <assert.h>

int main(void)
{
    config_t cfg;
    int value=0;
    config_init(&cfg);
    assert(config_read_string(&cfg, "app: { volume = 42; };"));
    assert(config_lookup_int(&cfg, "app.volume", &value) && value == 42);
    assert(!config_lookup_int(&cfg, "app.missing", &value));
    config_destroy(&cfg);
    config_init(&cfg);
    assert(!config_read_string(&cfg, "app = ;"));
    assert(config_error_type(&cfg) == CONFIG_ERR_PARSE);
    config_destroy(&cfg);
    return 0;
}
