/* SPDX-License-Identifier: MIT */
#include <ass/ass.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "Échec ligne %d\n", __LINE__); return 1; } } while (0)

int main(int argc, char **argv)
{
    char script[] =
        "[Script Info]\nScriptType: v4.00+\nPlayResX: 320\nPlayResY: 180\nWrapStyle: 0\n"
        "[V4+ Styles]\n"
        "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
        "Style: Default,DejaVu Sans,20,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,1,0,2,12,12,10,1\n"
        "[Events]\n"
        "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
        "Dialogue: 0,0:00:00.50,0:00:02.00,Default,,0,0,0,,"
        "Essai café — العربية שלום 123 — segmentation et rendu Unicode.\n";
    REQUIRE(argc == 3);
    REQUIRE(ass_library_version() == LIBASS_VERSION);
    ASS_Library *library = ass_library_init();
    REQUIRE(library != NULL);
    ASS_Renderer *renderer = ass_renderer_init(library);
    REQUIRE(renderer != NULL);
    ass_set_frame_size(renderer,320,180);
    ass_set_storage_size(renderer,320,180);
    ass_set_fonts(renderer,argv[2],"DejaVu Sans",ASS_FONTPROVIDER_FONTCONFIG,argv[1],1);
    ASS_Track *track=ass_read_memory(library,script,strlen(script),NULL);
    REQUIRE(track != NULL && track->n_events == 1);
    REQUIRE(ass_track_set_feature(track,ASS_FEATURE_WRAP_UNICODE,1)==0);
    int change=0;
    REQUIRE(ass_render_frame(renderer,track,10,&change)==NULL);
    ASS_Image *image=ass_render_frame(renderer,track,1000,&change);
    REQUIRE(image != NULL);
    uint64_t pixels=0, sum=0;
    unsigned images=0;
    int wrapped=0, baseline=image->dst_y;
    for (;image;image=image->next) {
        REQUIRE(image->w>=0 && image->h>=0);
        REQUIRE(image->dst_x>=0 && image->dst_y>=0 &&
                image->dst_x+image->w<=320 && image->dst_y+image->h<=180);
        if (image->dst_y < baseline-15 || image->dst_y > baseline+15) wrapped=1;
        for(int y=0;y<image->h;y++)
            for(int x=0;x<image->w;x++) {
                unsigned v=image->bitmap[y*image->stride+x];
                pixels += v != 0;
                sum += v;
            }
        ++images;
    }
    REQUIRE(images>0 && pixels>0 && sum>0 && wrapped);
    REQUIRE(ass_render_frame(renderer,track,2500,&change)==NULL);
    printf("PASS rendu ASS Unicode : %u images, %llu pixels, somme %llu, wrap actif\n",
           images,(unsigned long long)pixels,(unsigned long long)sum);
    ass_free_track(track);

    /* Pas d'espace ASCII : le découpage aux traits d'union dépend du moteur Unicode. */
    char *text = strstr(script,"Essai café");
    REQUIRE(text != NULL);
    strcpy(text,"alpha-beta-gamma-delta-epsilon-zeta-eta-theta-kappa.\n");
    uint64_t geometry[2] = {0,0};
    for (int feature=0;feature<2;feature++) {
        track=ass_read_memory(library,script,strlen(script),NULL);
        REQUIRE(track != NULL);
        REQUIRE(ass_track_set_feature(track,ASS_FEATURE_WRAP_UNICODE,feature)==0);
        image=ass_render_frame(renderer,track,1000,&change);
        REQUIRE(image != NULL);
        for (;image;image=image->next) {
            geometry[feature]=geometry[feature]*131u+(unsigned)image->dst_x;
            geometry[feature]=geometry[feature]*131u+(unsigned)image->dst_y;
            geometry[feature]=geometry[feature]*131u+(unsigned)image->w;
            geometry[feature]=geometry[feature]*131u+(unsigned)image->h;
        }
        ass_free_track(track);
    }
    REQUIRE(geometry[0]!=geometry[1]);
    printf("PASS wrap Unicode différentiel : %llu / %llu\n",
           (unsigned long long)geometry[0],(unsigned long long)geometry[1]);
    ass_renderer_done(renderer);
    ass_library_done(library);
    return 0;
}
