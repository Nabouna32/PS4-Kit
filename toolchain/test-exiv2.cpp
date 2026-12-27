/* SPDX-License-Identifier: MIT */
#include <exiv2/exiv2.hpp>
#include <exiv2/convert.hpp>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <cstdio>
static bool test(const char *file,const char *mime,bool png)
{
    std::ifstream stream(file,std::ios::binary);
    if(!stream) return false;
    std::vector<Exiv2::byte> bytes((std::istreambuf_iterator<char>(stream)),{});
    if(bytes.empty()) return false;
    auto image=Exiv2::ImageFactory::open(bytes.data(),bytes.size());
    if(!image) return false;
    image->readMetadata();
    const auto &exif=image->exifData();
    auto width=exif.findKey(Exiv2::ExifKey("Exif.Image.ImageWidth"));
    auto height=exif.findKey(Exiv2::ExifKey("Exif.Image.ImageLength"));
    auto orient=exif.findKey(Exiv2::ExifKey("Exif.Image.Orientation"));
    bool ok=width!=exif.end() && height!=exif.end() && orient!=exif.end() &&
        width->toInt64()==2 && height->toInt64()==2 && orient->toInt64()==1 && image->mimeType()==mime;
    if(png) ok=ok && image->comment()=="PS4 Kit original PNG";
    std::printf("Exiv2 %s: EXIF 2x2 orientation 1, %s\n",mime,ok?"OK":"ECHEC");
    return ok;
}
int main(int argc,char **argv)
{
    if(argc!=4 || Exiv2::versionString()!="0.28.9") return 1;
    try {
        std::string latin="caf\xE9";
        if(!Exiv2::convertStringCharset(latin,"ISO-8859-1","UTF-8") || latin!="caf\xC3\xA9") return 2;
        if(!test(argv[1],"image/tiff",false) || !test(argv[2],"image/png",true) || !test(argv[3],"image/jxl",false)) return 3;
        std::puts("Exiv2 : conversion iconv réelle, TIFF/PNG zTXt/JXL brob Exif exacts");
    } catch(const Exiv2::Error &error) {
        std::fprintf(stderr,"Exiv2 : %s\n",error.what()); return 4;
    }
    return 0;
}
