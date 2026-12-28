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
#ifdef EXV_HAVE_XMP_TOOLKIT
static bool xmpRoundTrip()
{
    Exiv2::XmpData original, decoded;
    original["Xmp.xmp.CreatorTool"]="PS4 Kit";
    original["Xmp.xmp.Label"]="caf\xC3\xA9 \xF0\x9F\x8E\xB5";
    original["Xmp.dc.format"]="image/png";
    std::string packet;
    if(Exiv2::XmpParser::encode(packet,original)!=0 || packet.empty() ||
       Exiv2::XmpParser::decode(decoded,packet)!=0) return false;
    for(const auto& item:original){
        const auto it=decoded.findKey(Exiv2::XmpKey(item.key()));
        if(it==decoded.end() || it->toString()!=item.toString()) return false;
    }
    std::puts("Exiv2 XMP : trois propriétés Unicode sérialisées et relues");
    return true;
}
static bool video(const char* file,const char* mime,const char* duration,long expected,bool dimensions)
{
    std::ifstream stream(file,std::ios::binary);
    if(!stream) return false;
    std::vector<Exiv2::byte> bytes((std::istreambuf_iterator<char>(stream)),{});
    if(bytes.empty()) return false;
    auto image=Exiv2::ImageFactory::open(bytes.data(),bytes.size());
    if(!image) return false;
    image->readMetadata();
    const auto& x=image->xmpData();
    const auto d=x.findKey(Exiv2::XmpKey(duration));
    if(image->mimeType()!=mime || d==x.end() || d->toInt64()!=expected) return false;
    if(dimensions){
        const auto w=x.findKey(Exiv2::XmpKey("Xmp.video.Width"));
        const auto h=x.findKey(Exiv2::XmpKey("Xmp.video.Height"));
        if(w==x.end() || h==x.end() || w->toInt64()!=64 || h->toInt64()!=48) return false;
    }
#ifdef EXIV2_TEST_ASF_METADATA
    if(std::string(mime)=="video/asf"){
        const auto vc=x.findKey(Exiv2::XmpKey("Xmp.video.CodecName"));
        const auto vi=x.findKey(Exiv2::XmpKey("Xmp.video.CodecInfo"));
        const auto ac=x.findKey(Exiv2::XmpKey("Xmp.audio.CodecName"));
        if(vc==x.end() || vc->toString()!="wmv2" || vi==x.end() || vi->toString()!="WMV2") return false;
        if(expected==10000000 ? ac!=x.end() : ac==x.end() || ac->toString()!="Windows Media Audio V8") return false;
    }
#endif
    std::printf("Exiv2 %s : durée %ld, %s\n",mime,expected,dimensions?"64x48":"dimensions non qualifiées");
    return true;
}
#endif
int main(int argc,char **argv)
{
#ifdef EXV_HAVE_XMP_TOOLKIT
#ifdef EXIV2_TEST_ASF_METADATA
    if(argc!=9) return 1;
#else
    if(argc!=8) return 1;
#endif
    if(!Exiv2::XmpParser::initialize()) return 1;
#else
    if(argc!=4) return 1;
#endif
    if(Exiv2::versionString()!="0.28.9") return 1;
    try {
        std::string latin="caf\xE9";
        if(!Exiv2::convertStringCharset(latin,"ISO-8859-1","UTF-8") || latin!="caf\xC3\xA9") return 2;
        if(!test(argv[1],"image/tiff",false) || !test(argv[2],"image/png",true) || !test(argv[3],"image/jxl",false)) return 3;
        std::puts("Exiv2 : conversion iconv réelle, TIFF/PNG zTXt/JXL brob Exif exacts");
#ifdef EXV_HAVE_XMP_TOOLKIT
        if(!xmpRoundTrip() ||
           !video(argv[4],"video/quicktime","Xmp.video.Duration",1000,true) ||
           !video(argv[5],"video/matroska","Xmp.video.Duration",1000,true) ||
           !video(argv[6],"video/riff","Xmp.video.Duration",999,true)
#ifdef EXIV2_TEST_ASF_METADATA
           || !video(argv[7],"video/asf","Xmp.video.SendDuration",10000000,true)
           || !video(argv[8],"video/asf","Xmp.video.SendDuration",10430000,true)
#else
           || !video(argv[7],"video/asf","Xmp.video.SendDuration",10000000,false)
#endif
           ) return 5;
        Exiv2::XmpParser::terminate();
#endif
    } catch(const Exiv2::Error &error) {
        std::fprintf(stderr,"Exiv2 : %s\n",error.what()); return 4;
    }
    return 0;
}
