/* SPDX-License-Identifier: MIT */
#include <pugixml.hpp>
#include <cstdio>
#include <cstring>
#include <string>
struct Writer final : pugi::xml_writer {
    std::string bytes;
    void write(const void *data, size_t size) override {
        bytes.append(static_cast<const char *>(data), size);
    }
};
int main(int argc, char **argv)
{
    static_assert(PUGIXML_VERSION == 1160 && sizeof(pugi::char_t) == 1, "ABI pugixml inattendue");
    if (argc != 2) return 1;
    pugi::xml_document doc;
    const char xml[] = "<catalogue><item price='3'>caf\xC3\xA9</item><item price='7'>\xF0\x9F\x98\x80</item></catalogue>";
    if (!doc.load_buffer(xml, sizeof(xml)-1, pugi::parse_default, pugi::encoding_utf8)) return 2;
    auto item=doc.select_node("/catalogue/item[@price > 5]").node();
    if (!item || std::strcmp(item.child_value(),"\xF0\x9F\x98\x80")) return 3;
    auto vars=pugi::xpath_variable_set();
    if (!vars.set("limit", 5.0)) return 4;
    pugi::xpath_query sum("sum(/catalogue/item[@price > $limit]/@price)", &vars);
    if (sum.evaluate_number(doc)!=7.0) return 5;
    item.ensure_attribute("active").set_value(true);
    item.ensure_child("label").text().set("original");
    Writer utf16;
    doc.save(utf16,"",pugi::format_raw|pugi::format_write_bom,pugi::encoding_utf16_le);
    pugi::xml_document decoded;
    if (!decoded.load_buffer(utf16.bytes.data(),utf16.bytes.size()) ||
        !decoded.select_node("/catalogue/item[@active='true']/label") ||
        std::strcmp(decoded.select_node("/catalogue/item[1]").node().child_value(),"caf\xC3\xA9")) return 6;
    if (!decoded.save_file(argv[1],"",pugi::format_raw,pugi::encoding_utf8)) return 7;
    pugi::xml_document loaded;
    if (!loaded.load_file(argv[1]) || loaded.select_nodes("/catalogue/item").size()!=2) return 8;
    pugi::xml_document empty;
    if (empty.load_string("").status!=pugi::status_no_document_element) return 9;
    std::printf("pugixml 1.16 : DOM/XPath, UTF-8/UTF-16 %zu octets, fichier synthétique, document vide refusé\n",utf16.bytes.size());
    return 0;
}
