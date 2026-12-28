/* SPDX-License-Identifier: MIT */
#include <plist/plist++.h>
#include <cstdio>
#include <string>
#define main test_c_plist
#include "test-libplist.c"
#undef main
int main()
{
    REQUIRE(test_c_plist()==0);
    PList::Dictionary dictionary;
    PList::String text("Unicode café 日本語");
    dictionary.Set("name",text);
    REQUIRE(dictionary.size()==1);
    const auto *node=dynamic_cast<PList::String*>(dictionary["name"]);
    REQUIRE(node && node->GetValue()=="Unicode café 日本語");
    auto xml=dictionary.ToXml();
    auto binary=dictionary.ToBin();
    REQUIRE(!xml.empty() && !binary.empty());
    PList::Dictionary copy(dictionary);
    REQUIRE(copy.size()==1);
    const auto *copyNode=dynamic_cast<PList::String*>(copy["name"]);
    REQUIRE(copyNode && copyNode->GetValue()==node->GetValue());
    std::puts("PASS libplist++ dictionnaire, copie, XML/binaire");
    return 0;
}
