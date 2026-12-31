// SPDX-License-Identifier: MIT
#include <ebml/EbmlHead.h>
#include <ebml/EbmlStream.h>
#include <ebml/EbmlVersion.h>
#include <ebml/MemIOCallback.h>
#include <ebml/MemReadIOCallback.h>
#include <matroska/KaxSemantic.h>
#include <matroska/KaxVersion.h>
#include <memory>
#include <string>

int main()
{
    using namespace libebml;
    using namespace libmatroska;
    if (EbmlCodeVersion != "1.4.7" || KaxCodeVersion != "1.7.2") return 1;
    // Container metadata of an original test, without any encoded media.
    KaxTitle title;
    const std::string expected = "Mire audio écran";
    title.SetValueUTF8(expected);
    MemIOCallback written(128);
    const auto rendered = title.Render(written, true);
    if (!rendered || rendered != written.getFilePointer()) return 2;
    MemReadIOCallback input(written.GetDataBuffer(), written.getFilePointer());
    EbmlStream reader(input);
    std::unique_ptr<EbmlElement> element(reader.FindNextID(KaxTitle::ClassInfos, rendered));
    auto *parsed = dynamic_cast<KaxTitle *>(element.get());
    if (!parsed || !parsed->ValidateSize()) return 3;
    parsed->ReadData(input);
    return parsed->GetValueUTF8() == expected && input.getFilePointer() == rendered ? 0 : 4;
}
