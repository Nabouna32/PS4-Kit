// SPDX-License-Identifier: MIT
#include <toml++/toml.hpp>
#include <cassert>
#include <sstream>

int main()
{
    static_assert(TOML_LIB_MAJOR == 3 && TOML_LIB_MINOR == 5 && TOML_LIB_PATCH == 3);
    const auto table = toml::parse(R"(
title = "Kodi lab"
enabled = true
[video]
width = 1920
height = 1080
formats = ["h264", "hevc", "av1"]
)");
    assert(table["title"].value_or("") == std::string_view{"Kodi lab"});
    assert(table["enabled"].value_or(false));
    assert(table["video"]["width"].value_or(0) == 1920);
    const auto *formats = table["video"]["formats"].as_array();
    assert(formats && formats->size() == 3 && (*formats)[2].value_or("") == std::string_view{"av1"});
    std::ostringstream stream;
    stream << table;
    const auto roundtrip = toml::parse(stream.str());
    assert(roundtrip == table);
    bool rejected = false;
    try {
        (void)toml::parse("duplicate = 1\nduplicate = 2\n");
    } catch (const toml::parse_error &) {
        rejected = true;
    }
    assert(rejected);
    return 0;
}
