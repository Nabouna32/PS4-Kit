/* SPDX-License-Identifier: MIT */
#include <tiffio.hxx>
#include <array>
#include <cstdint>
#include <cstdio>
#include <sstream>
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "TIFF stream ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
int main()
{
    constexpr uint32_t width = 16, height = 8;
    std::array<uint8_t, width * height> source{}, restored{};
    for (size_t i = 0; i < source.size(); ++i) source[i] = static_cast<uint8_t>(i + 17);
    std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
    TIFF *tif = TIFFStreamOpen("kit-stream", static_cast<std::ostream *>(&stream));
    CHECK(tif);
    CHECK(TIFFSetField(tif, TIFFTAG_IMAGEWIDTH, width));
    CHECK(TIFFSetField(tif, TIFFTAG_IMAGELENGTH, height));
    CHECK(TIFFSetField(tif, TIFFTAG_BITSPERSAMPLE, 8));
    CHECK(TIFFSetField(tif, TIFFTAG_SAMPLESPERPIXEL, 1));
    CHECK(TIFFSetField(tif, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK));
    CHECK(TIFFSetField(tif, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG));
    CHECK(TIFFSetField(tif, TIFFTAG_ROWSPERSTRIP, height));
    CHECK(TIFFSetField(tif, TIFFTAG_COMPRESSION, COMPRESSION_ZSTD));
    CHECK(TIFFWriteEncodedStrip(tif, 0, source.data(), source.size()) == static_cast<tmsize_t>(source.size()));
    TIFFClose(tif);
    CHECK(!stream.str().empty());
    stream.seekg(0);
    tif = TIFFStreamOpen("kit-stream", static_cast<std::istream *>(&stream));
    CHECK(tif);
    CHECK(TIFFReadEncodedStrip(tif, 0, restored.data(), restored.size()) == static_cast<tmsize_t>(restored.size()));
    TIFFClose(tif);
    CHECK(source == restored);
    std::puts("TIFF C++ stream Zstd mémoire : PASS");
    return 0;
}
