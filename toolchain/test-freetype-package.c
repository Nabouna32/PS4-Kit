/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <string.h>
#include "../samples/freetype/probe.h"
int main(int argc,char **argv)
{
    if(argc != 2) return 1;
    FT_Library library;
    FT_Int major,minor,patch;
    FT_Face face;
    if(FT_Init_FreeType(&library)) return 1;
    FT_Library_Version(library,&major,&minor,&patch);
    if(major!=2 || minor!=15 || patch!=0 || FT_New_Face(library,argv[1],0,&face)) {
        FT_Done_FreeType(library); return 1;
    }
    const char *postscript=FT_Get_Postscript_Name(face);
    int status=(!face->family_name || strcmp(face->family_name,"DejaVu Sans")
        || !postscript || strcmp(postscript,"DejaVuSans")
        || !FT_Get_Char_Index(face,0xe9) || !FT_Get_Char_Index(face,'A'));
    if(!status) printf("FreeType %d.%d.%d : famille %s, PostScript %s\n",major,minor,patch,face->family_name,postscript);
    FT_Done_Face(face);
    FT_Done_FreeType(library);
    if(status) return 1;
    return render_glyph(argc,argv);
}
