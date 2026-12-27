/* SPDX-License-Identifier: MIT */
#include <taglib/id3v2framefactory.h>
#include <taglib/id3v2header.h>
#include <taglib/id3v2frame.h>
#include <taglib/tbytevector.h>
#include <zlib.h>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
static void synch(TagLib::ByteVector &v,unsigned n)
{
    for(int shift=21;shift>=0;shift-=7) v.append(static_cast<char>((n>>shift)&0x7f));
}
int main()
{
    const std::string text="PS4 Kit original compressed title";
    std::string payload(1, char(3)); // ID3v2.4 UTF-8.
    payload+=text;
    uLongf bytes=compressBound(payload.size());
    std::vector<unsigned char> compressed(bytes);
    if(compress2(compressed.data(),&bytes,reinterpret_cast<const unsigned char *>(payload.data()),payload.size(),Z_BEST_COMPRESSION)!=Z_OK) return 1;
    TagLib::ByteVector frame("TIT2",4);
    synch(frame,static_cast<unsigned>(bytes)+4);
    frame.append(char(0));
    frame.append(char(0x09)); // compression and data length indicator.
    synch(frame,static_cast<unsigned>(payload.size()));
    frame.append(TagLib::ByteVector(reinterpret_cast<const char *>(compressed.data()),static_cast<unsigned>(bytes)));
    TagLib::ByteVector tag("ID3",3);
    tag.append(char(4)); tag.append(char(0)); tag.append(char(0));
    synch(tag,frame.size());
    TagLib::ID3v2::Header header(tag);
    std::unique_ptr<TagLib::ID3v2::Frame> read(TagLib::ID3v2::FrameFactory::instance()->createFrame(frame,&header));
    if(!read || read->toString().to8Bit(true)!=text) return 2;
    std::printf("TagLib ID3v2.4 : TIT2 zlib compressé %lu octets, texte exact\n",static_cast<unsigned long>(bytes));
    return 0;
}
