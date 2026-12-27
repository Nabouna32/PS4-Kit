/* SPDX-License-Identifier: MIT */
#include <taglib/tag_c.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv)
{
    if(argc!=4) return 1;
    const char title[]="C UTF-8 caf\xC3\xA9";
    taglib_set_strings_unicode(1);
    for(int i=1;i<argc;++i) {
        TagLib_File *file=taglib_file_new(argv[i]);
        if(!file || !taglib_file_is_valid(file)) return 2;
        TagLib_Tag *tag=taglib_file_tag(file);
        if(!tag) return 3;
        taglib_tag_set_title(tag,title);
        taglib_tag_set_track(tag,5);
        if(!taglib_file_save(file)) return 4;
        taglib_file_free(file);
        file=taglib_file_new(argv[i]);
        if(!file || !taglib_file_is_valid(file)) return 5;
        tag=taglib_file_tag(file);
        const TagLib_AudioProperties *props=taglib_file_audioproperties(file);
        char *value=tag?taglib_tag_title(tag):NULL;
        int ok=value && !strcmp(value,title) && taglib_tag_track(tag)==5 &&
               props && taglib_audioproperties_samplerate(props)==48000 &&
               taglib_audioproperties_channels(props)==1;
        taglib_tag_free_strings();
        taglib_file_free(file);
        if(!ok) return 6;
        printf("TagLib C : %s Unicode/track 5, propriétés intactes\n",argv[i]);
    }
    return 0;
}
