/* SPDX-License-Identifier: MIT */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <stdio.h>
static unsigned calls;
#ifdef __cplusplus
extern "C" {
#endif
void __real_hb_shape(hb_font_t *font,hb_buffer_t *buffer,const hb_feature_t *features,unsigned count);
void __wrap_hb_shape(hb_font_t *font,hb_buffer_t *buffer,const hb_feature_t *features,unsigned count)
{
    ++calls;
    __real_hb_shape(font,buffer,features,count);
}
#ifdef __cplusplus
}
#endif
int main(int argc,char **argv)
{
    FT_Library library=NULL; FT_Face face=NULL;
    if(argc!=2 || FT_Init_FreeType(&library) ||
       FT_New_Face(library,argv[1],0,&face) || FT_Set_Pixel_Sizes(face,0,24))
        return 1;
    FT_Error err=FT_Load_Char(face,'A',FT_LOAD_FORCE_AUTOHINT | FT_LOAD_RENDER);
    int ok=!err && face->glyph->bitmap.buffer && face->glyph->bitmap.width && calls>0;
    printf("FreeType auto-hint : %u appels réels hb_shape, %s\n",calls,ok?"OK":"ECHEC");
    FT_Done_Face(face); FT_Done_FreeType(library);
    return ok?0:2;
}
