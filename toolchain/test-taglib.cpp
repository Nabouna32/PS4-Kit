/* SPDX-License-Identifier: MIT */
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/audioproperties.h>
#include <taglib/tstring.h>
#include <zlib.h>
#include <cstdio>
#include <cstring>
#include <string>
int main(int argc,char **argv)
{
    if(argc!=4 || std::strcmp(zlibVersion(),ZLIB_VERSION)) return 1;
    const std::string title="M\xC3\xA9tadonn\xC3\xA9" "es \xF0\x9F\x98\x80";
    for(int i=1;i<argc;++i) {
        int length, rate, channels;
        {
            TagLib::FileRef ref(argv[i]);
            if(ref.isNull() || !ref.tag() || !ref.audioProperties()) return 2;
            auto p=ref.audioProperties();
            length=p->lengthInMilliseconds(); rate=p->sampleRate(); channels=p->channels();
            if(length<=0 || rate!=48000 || channels!=1) return 3;
            ref.tag()->setTitle(TagLib::String(title,TagLib::String::UTF8));
            ref.tag()->setArtist(TagLib::String("PS4 Kit"));
            ref.tag()->setTrack(7);
            if(!ref.save()) return 4;
        }
        TagLib::FileRef ref(argv[i]);
        if(ref.isNull() || !ref.tag() || !ref.audioProperties() ||
           ref.tag()->title().to8Bit(true)!=title ||
           ref.tag()->artist().to8Bit(true)!="PS4 Kit" ||
           ref.tag()->track()!=7 || ref.audioProperties()->lengthInMilliseconds()!=length ||
           ref.audioProperties()->sampleRate()!=rate || ref.audioProperties()->channels()!=channels) return 5;
        std::printf("TagLib : %s Unicode/track 7, durée %d ms, %d Hz/%d canal, propriétés intactes\n",argv[i],length,rate,channels);
    }
    return 0;
}
