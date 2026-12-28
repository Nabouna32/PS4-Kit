/* SPDX-License-Identifier: MIT */
#include <tinyxml.h>
#include <cstdio>
#include <cstring>
#include <string>
#if defined(PS4KIT_TEST_TINYXML_PAIR)
#include <tinyxml2.h>
#endif
#ifndef TIXML_USE_STL
#error TinyXML historique : profil STL obligatoire
#endif
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "TinyXML legacy ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
static const std::string source = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><root count=\"42\" ratio=\"1.25\"><label>Été &amp; &#x1F600;</label><raw><![CDATA[text <&>]]></raw></root>";
static int inspect(const TiXmlDocument& doc)
{
    CHECK(!doc.Error());
    const TiXmlElement *root = doc.RootElement();
    CHECK(root && root->ValueStr() == "root");
    int count = 0;
    double ratio = 0;
    CHECK(root->QueryIntAttribute("count", &count) == TIXML_SUCCESS && count == 42);
    CHECK(root->QueryDoubleAttribute("ratio", &ratio) == TIXML_SUCCESS && ratio == 1.25);
    CHECK(root->QueryIntAttribute("absent", &count) == TIXML_NO_ATTRIBUTE);
    const TiXmlElement *label = root->FirstChildElement("label");
    const TiXmlElement *raw = root->FirstChildElement("raw");
    CHECK(label && label->GetText() && std::string(label->GetText()) == "Été & 😀");
    CHECK(raw && raw->GetText() && std::string(raw->GetText()) == "text <&>");
    return 0;
}
int main(int argc, char **argv)
{
    CHECK(argc == 2);
    CHECK(TIXML_MAJOR_VERSION == 2 && TIXML_MINOR_VERSION == 6 && TIXML_PATCH_VERSION == 2);
    TiXmlDocument doc;
    doc.Parse(source.c_str(), nullptr, TIXML_ENCODING_UTF8);
    CHECK(inspect(doc) == 0);
    TiXmlElement *root = doc.RootElement();
    CHECK(root);
    TiXmlElement added("added");
    added.SetAttribute("name", std::string("Kit"));
    added.InsertEndChild(TiXmlText("original"));
    CHECK(root->InsertEndChild(added));
    TiXmlPrinter printer;
    CHECK(doc.Accept(&printer));
    std::string serialized = printer.Str();
    CHECK(serialized.find("added") != std::string::npos);
    TiXmlDocument replay;
    replay.Parse(serialized.c_str(), nullptr, TIXML_ENCODING_UTF8);
    CHECK(inspect(replay) == 0);
    CHECK(replay.RootElement()->FirstChildElement("added"));
    CHECK(replay.SaveFile(argv[1]));
    TiXmlDocument loaded;
    CHECK(loaded.LoadFile(argv[1], TIXML_ENCODING_UTF8));
    CHECK(inspect(loaded) == 0);
#if defined(PS4KIT_TEST_TINYXML_PAIR)
    tinyxml2::XMLDocument modern;
    CHECK(modern.Parse(source.c_str()) == tinyxml2::XML_SUCCESS);
    const tinyxml2::XMLElement *other = modern.RootElement();
    CHECK(other && other->IntAttribute("count") == 42);
    CHECK(std::string(other->FirstChildElement("label")->GetText()) == "Été & 😀");
#endif
    std::puts("TinyXML legacy : STL, DOM, Unicode, CDATA, attributs et fichier original");
    return 0;
}
