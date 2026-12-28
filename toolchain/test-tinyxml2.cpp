/* SPDX-License-Identifier: MIT */
#include <tinyxml2.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
int main(int argc,char** argv)
{
    REQUIRE(argc==2 && TINYXML2_MAJOR_VERSION==11 && TINYXML2_MINOR_VERSION==0 && TINYXML2_PATCH_VERSION==0);
    using namespace tinyxml2;
    const std::string source="<?xml version=\"1.0\" encoding=\"UTF-8\"?><root count=\"4294967297\" value=\"3.5\"><name>caf&#xE9; &#x1F3B5;</name><item id=\"1\"/><item id=\"2\"/></root>";
    XMLDocument doc;
    REQUIRE(doc.Parse(source.data(),source.size())==XML_SUCCESS);
    auto* root=doc.RootElement();
    REQUIRE(root && !std::strcmp(root->Name(),"root"));
    int64_t count=0; double value=0;
    REQUIRE(root->QueryInt64Attribute("count",&count)==XML_SUCCESS && count==INT64_C(4294967297));
    REQUIRE(root->QueryDoubleAttribute("value",&value)==XML_SUCCESS && value==3.5);
    auto* name=root->FirstChildElement("name");
    REQUIRE(name && name->GetText() && !std::strcmp(name->GetText(),"caf\xC3\xA9 \xF0\x9F\x8E\xB5"));
    auto* first=root->FirstChildElement("item");
    REQUIRE(first && first->IntAttribute("id")==1);
    auto* next=first->NextSiblingElement("item");
    REQUIRE(next && next->IntAttribute("id")==2);
    auto* added=doc.NewElement("extra");
    added->SetAttribute("active",true);
    added->SetText("kit & XML");
    root->InsertEndChild(added);
    XMLPrinter printer;
    doc.Print(&printer);
    XMLDocument again;
    REQUIRE(again.Parse(printer.CStr(),printer.CStrSize()-1)==XML_SUCCESS);
    auto* extra=again.RootElement()?again.RootElement()->FirstChildElement("extra"):nullptr;
    REQUIRE(extra && extra->BoolAttribute("active") && extra->GetText());
    REQUIRE(!std::strcmp(extra->GetText(),"kit & XML"));
    // Chemin de test explicitement fourni, jamais un fichier utilisateur.
    REQUIRE(again.SaveFile(argv[1])==XML_SUCCESS);
    XMLDocument file;
    REQUIRE(file.LoadFile(argv[1])==XML_SUCCESS);
    auto* file_root=file.RootElement();
    REQUIRE(file_root && file_root->Int64Attribute("count")==INT64_C(4294967297));
    auto* file_name=file_root->FirstChildElement("name");
    REQUIRE(file_name && file_name->GetText() && !std::strcmp(file_name->GetText(),"caf\xC3\xA9 \xF0\x9F\x8E\xB5"));
    // Refus ordinaire d'un document inachevé, sans cas de sécurité.
    XMLDocument incomplete;
    REQUIRE(incomplete.Parse("<root>")!=XML_SUCCESS);
    std::puts("TinyXML2 : DOM, Unicode, entités numériques valides, mémoire/fichier et erreur de syntaxe ordinaire");
    return 0;
}
