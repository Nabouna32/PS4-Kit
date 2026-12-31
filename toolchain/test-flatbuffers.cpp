/* SPDX-License-Identifier: MIT */
#include "test-flatbuffers_generated.h"
#include <flatbuffers/flexbuffers.h>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>
#if defined(PS4KIT_TEST_FB_PARSER)
#include <flatbuffers/idl.h>
#include <fstream>
#include <iterator>
#include <string>
#include <type_traits>

// Piers 23 renvoie un booléen de succès ; 26 renvoie un pointeur
// sur l’erreur (nullptr en cas de succès). Tester les deux contrats.
template<typename Result>
static bool json_success(Result result)
{
    if constexpr (std::is_same_v<Result, bool>)
        return result;
    else {
        static_assert(std::is_pointer_v<Result>);
        return result == nullptr;
    }
}
#endif

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "FlatBuffers ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
static constexpr uint64_t id = 9007199254741009ULL;
static const char label[] = "Mire é";
static const std::vector<int32_t> values{-7, 0, 42};

static int inspect(const uint8_t *data, size_t size)
{
    flatbuffers::Verifier verifier(data, size);
    CHECK(KitProof::VerifyItemBuffer(verifier));
    CHECK(KitProof::ItemBufferHasIdentifier(data));
    const auto *item = KitProof::GetItem(data);
    CHECK(item->id() == id && item->label() && item->label()->str() == label);
    CHECK(item->values() && item->values()->size() == values.size());
    for (size_t i = 0; i < values.size(); ++i)
        CHECK(item->values()->Get(static_cast<flatbuffers::uoffset_t>(i)) == values[i]);
    CHECK(item->kind() == KitProof::Kind::Sample && item->point());
    CHECK(item->point()->x() == 1.5f && item->point()->y() == -2.25f);
    auto object = KitProof::UnPackItem(data);
    CHECK(object && object->id == id && object->label == label && object->values == values);
    flatbuffers::FlatBufferBuilder second;
    const auto copy = KitProof::CreateItem(second, object.get());
    KitProof::FinishItemBuffer(second, copy);
    flatbuffers::Verifier again(second.GetBufferPointer(), second.GetSize());
    CHECK(KitProof::VerifyItemBuffer(again));
    CHECK(KitProof::GetItem(second.GetBufferPointer())->id() == id);
    return 0;
}
int main(int argc, char **argv)
{
    flatbuffers::FlatBufferBuilder builder;
    auto text = builder.CreateString(label);
    auto ints = builder.CreateVector(values);
    KitProof::Point point(1.5f, -2.25f);
    const auto item = KitProof::CreateItem(builder, id, text, ints, KitProof::Kind::Sample, &point);
    KitProof::FinishItemBuffer(builder, item);
    CHECK(inspect(builder.GetBufferPointer(), builder.GetSize()) == 0);

    flexbuffers::Builder flex;
    auto map = flex.StartMap();
    flex.Int("value", 42);
    flex.String("label", label);
    flex.EndMap(map);
    flex.Finish();
    const auto result = flexbuffers::GetRoot(flex.GetBuffer()).AsMap();
    CHECK(result["value"].AsInt64() == 42 && result["label"].AsString().str() == label);
#if defined(PS4KIT_TEST_FB_PARSER)
    CHECK(argc == 4);
    std::ifstream schema_file(argv[1]), json_file(argv[2]), binary_file(argv[3], std::ios::binary);
    CHECK(schema_file && json_file && binary_file);
    std::string schema((std::istreambuf_iterator<char>(schema_file)), {});
    std::string json((std::istreambuf_iterator<char>(json_file)), {});
    std::vector<uint8_t> binary((std::istreambuf_iterator<char>(binary_file)), {});
    CHECK(inspect(binary.data(), binary.size()) == 0);
    flatbuffers::Parser parser;
    parser.opts.strict_json = true;
    CHECK(parser.Parse(schema.c_str()));
    CHECK(parser.ParseJson(json.c_str()));
    CHECK(inspect(parser.builder_.GetBufferPointer(), parser.builder_.GetSize()) == 0);
    std::string generated_json;
    CHECK(json_success(flatbuffers::GenerateText(parser, parser.builder_.GetBufferPointer(), &generated_json)));
    CHECK(parser.ParseJson(generated_json.c_str()));
    CHECK(inspect(parser.builder_.GetBufferPointer(), parser.builder_.GetSize()) == 0);
#else
    (void)argc; (void)argv;
#endif
    std::puts("FlatBuffers : schéma exact, entier 64 bits, texte Unicode, objet et FlexBuffers");
    return 0;
}
