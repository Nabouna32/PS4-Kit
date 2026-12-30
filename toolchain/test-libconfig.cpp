// SPDX-License-Identifier: MIT
#include <libconfig.h++>
#include <cassert>

int main()
{
    libconfig::Config cfg;
    cfg.readString("app: { volume = 42; };");
    int value=0;
    assert(cfg.lookupValue("app.volume", value) && value == 42);
    assert(!cfg.lookupValue("app.missing", value));
    try {
        cfg.readString("app = ;");
        assert(false);
    } catch (const libconfig::ParseException &) {}
}
