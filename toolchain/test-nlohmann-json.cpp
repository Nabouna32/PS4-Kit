/* SPDX-License-Identifier: MIT */
#include <nlohmann/json.hpp>
#include <cstdio>
#include <string>
#include <vector>

using nlohmann::json;
#define REQUIRE(c) do { if (!(c)) { std::fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
int main()
{
    static_assert(NLOHMANN_JSON_VERSION_MAJOR==3 && NLOHMANN_JSON_VERSION_MINOR==12 &&
                  NLOHMANN_JSON_VERSION_PATCH==0);
    const auto doc = json::object({
      {"title","café 日本語 🎵"},
      {"tracks",json::array({1,2,3})},
      {"enabled",true},
      {"rate",1.25},
      {"nested",json::object({{"empty",nullptr}})}
    });
    REQUIRE(doc.at("title").get<std::string>()=="café 日本語 🎵");
    REQUIRE(doc.at("tracks").get<std::vector<int>>()==std::vector<int>({1,2,3}));
    REQUIRE(doc.at("enabled")==true && doc.at("rate")==1.25 && doc.at("nested").at("empty").is_null());
    const auto text=doc.dump();
    REQUIRE(json::parse(text)==doc);
    const auto ascii=doc.dump(-1,' ',true);
    REQUIRE(ascii.find("\\u00e9")!=std::string::npos && json::parse(ascii)==doc);
    REQUIRE(json::from_cbor(json::to_cbor(doc))==doc);
    REQUIRE(json::from_msgpack(json::to_msgpack(doc))==doc);
    bool missing=false, type=false;
    try { (void)doc.at("missing"); } catch (const json::out_of_range&) { missing=true; }
    try { (void)doc.at("title").get<int>(); } catch (const json::type_error&) { type=true; }
    REQUIRE(missing && type);
    std::puts("PASS JSON objets, tableaux, Unicode, CBOR/MessagePack et erreurs API");
    return 0;
}
