/* SPDX-License-Identifier: MIT */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ft.h>
#include <hb-ot.h>
#include <hb-subset.h>
#include <hb-vector.h>
#include <hb-raster.h>
#include <zlib.h>
#include <stdio.h>
#include <string.h>

static int shape(hb_font_t *font, const char *text, hb_direction_t direction)
{
    hb_buffer_t *buffer = hb_buffer_create();
    hb_buffer_add_utf8(buffer,text,-1,0,-1);
    hb_buffer_set_direction(buffer,direction);
    hb_buffer_guess_segment_properties(buffer);
    hb_shape(font,buffer,NULL,0);
    unsigned count=0;
    hb_glyph_info_t *info=hb_buffer_get_glyph_infos(buffer,&count);
    int ok=count>0 && count<=strlen(text);
    for (unsigned i=0;i<count && ok;i++) {
        if (!info[i].codepoint) ok=0;
        if (i && ((direction==HB_DIRECTION_LTR && info[i].cluster<info[i-1].cluster) ||
                  (direction==HB_DIRECTION_RTL && info[i].cluster>info[i-1].cluster))) ok=0;
    }
    printf("HarfBuzz %s : %u glyphes, clusters directionnels %s\n",
           direction==HB_DIRECTION_LTR?"Latin":"Arabe",count,ok?"OK":"ECHEC");
    hb_buffer_destroy(buffer);
    return ok;
}
static int contains(const char *data,unsigned len,const char *pattern)
{
    size_t n=strlen(pattern);
    for (unsigned i=0;data && n<=len && i<=len-n;i++)
        if (!memcmp(data+i,pattern,n)) return 1;
    return 0;
}
static int vector(hb_font_t *font,hb_codepoint_t glyph,hb_vector_format_t format)
{
    hb_vector_draw_t *draw=hb_vector_draw_create_or_fail(format);
    if (!draw) return 0;
    hb_vector_draw_set_scale_factor(draw,1.f/64.f,1.f/64.f);
    int ok=hb_vector_draw_glyph_or_fail(draw,font,glyph,HB_VECTOR_EXTENTS_MODE_EXPAND);
    hb_blob_t *blob=ok?hb_vector_draw_render(draw):NULL;
    unsigned len=0;
    const char *data=blob?hb_blob_get_data(blob,&len):NULL;
    ok=data && len>20 && contains(data,len,format==HB_VECTOR_FORMAT_SVG?"<svg":"%PDF");
    printf("HarfBuzz vecteur %s : %u octets %s\n",format==HB_VECTOR_FORMAT_SVG?"SVG":"PDF",len,ok?"OK":"ECHEC");
    if (blob) hb_blob_destroy(blob);
    hb_vector_draw_destroy(draw);
    return ok;
}
static int raster(hb_font_t *font,hb_codepoint_t glyph)
{
    hb_raster_draw_t *draw=hb_raster_draw_create_or_fail();
    if (!draw) return 0;
    hb_raster_draw_set_scale_factor(draw,64.f,64.f);
    int ok=hb_raster_draw_glyph_or_fail(draw,font,glyph);
    hb_raster_image_t *image=ok?hb_raster_draw_render(draw):NULL;
    hb_raster_extents_t ext={0,0,0,0,0};
    if (image) hb_raster_image_get_extents(image,&ext);
    const uint8_t *pixels=image?hb_raster_image_get_buffer(image):NULL;
    ok=pixels && ext.width>0 && ext.height>0 && ext.width<=512 && ext.height<=512 &&
        ext.stride>=ext.width && ext.stride<4096;
    unsigned nonzero=0;
    if(ok) for(unsigned y=0;y<ext.height;y++) for(unsigned x=0;x<ext.width;x++)
        if(pixels[y*ext.stride+x]) ++nonzero;
    /* A8 masks are not PNG-serializable by HarfBuzz; paint an ordinary
       foreground outline into BGRA32 using the documented paint API. */
    hb_raster_paint_t *paint=ok&&nonzero?hb_raster_paint_create_or_fail():NULL;
    hb_glyph_extents_t glyph_extents;
    hb_raster_image_t *color=NULL;
    if(paint && hb_font_get_glyph_extents(font,glyph,&glyph_extents)) {
        hb_raster_paint_set_scale_factor(paint,64.f,64.f);
        hb_raster_paint_set_foreground(paint,HB_COLOR(0,0,0,255));
        hb_raster_paint_set_glyph_extents(paint,&glyph_extents);
        hb_raster_paint_glyph(paint,font,glyph);
        color=hb_raster_paint_render(paint);
    }
    hb_raster_extents_t color_ext={0,0,0,0,0};
    if(color) hb_raster_image_get_extents(color,&color_ext);
    ok=color && hb_raster_image_get_format(color)==HB_RASTER_FORMAT_BGRA32 &&
       color_ext.width>0 && color_ext.height>0 && color_ext.width<=512 && color_ext.height<=512;
    hb_blob_t *png=ok?hb_raster_image_serialize_to_png_or_fail(color):NULL;
    unsigned len=0;
    const char *bytes=png?hb_blob_get_data(png,&len):NULL;
    ok=bytes && len>8 && !memcmp(bytes,"\x89PNG\r\n\x1a\n",8);
    hb_raster_image_t *decoded=ok?hb_raster_image_create_or_fail():NULL;
    if(ok) ok=decoded && hb_raster_image_deserialize_from_png_or_fail(decoded,png);
    hb_raster_extents_t other={0,0,0,0,0};
    if(ok) {
        hb_raster_image_get_extents(decoded,&other);
        ok=other.width==color_ext.width && other.height==color_ext.height;
        const uint8_t *a=hb_raster_image_get_buffer(color), *b=hb_raster_image_get_buffer(decoded);
        unsigned alpha=0;
        for(unsigned y=0;y<other.height && ok;y++) {
            ok=!memcmp(a+y*color_ext.stride,b+y*other.stride,other.width*4);
            for(unsigned x=0;x<other.width;x++) if(a[y*color_ext.stride+x*4+3]) ++alpha;
        }
        ok=ok && alpha>0;
    }
    printf("HarfBuzz raster %ux%u : %u pixels non nuls, PNG %u octets %s\n",
           ext.width,ext.height,nonzero,len,ok?"OK":"ECHEC");
    if(decoded) hb_raster_image_destroy(decoded);
    if(png) hb_blob_destroy(png);
    if(color) hb_raster_image_destroy(color);
    if(paint) hb_raster_paint_destroy(paint);
    if(image) hb_raster_image_destroy(image);
    hb_raster_draw_destroy(draw);
    return ok;
}
static int subset(hb_face_t *face)
{
    hb_subset_input_t *input=hb_subset_input_create_or_fail();
    if(!input) return 0;
    hb_set_t *unicode=hb_subset_input_unicode_set(input);
    hb_set_add(unicode,'A');
    hb_face_t *reduced=hb_subset_or_fail(face,input);
    hb_font_t *font=reduced?hb_font_create(reduced):NULL;
    hb_codepoint_t g=0;
    if(font) hb_ot_font_set_funcs(font);
    int ok=font && hb_font_get_nominal_glyph(font,'A',&g) && g &&
           !hb_font_get_nominal_glyph(font,'Z',&g) &&
           hb_face_get_glyph_count(reduced)<hb_face_get_glyph_count(face);
    printf("HarfBuzz subset : %u glyphes %s\n",reduced?hb_face_get_glyph_count(reduced):0,ok?"OK":"ECHEC");
    if(font) hb_font_destroy(font);
    if(reduced) hb_face_destroy(reduced);
    hb_subset_input_destroy(input);
    return ok;
}
int main(int argc,char **argv)
{
    FT_Library library=NULL; FT_Face face=NULL;
    if(argc!=2 || strcmp(hb_version_string(),"15.2.0") ||
       strcmp(zlibVersion(),ZLIB_VERSION) ||
       FT_Init_FreeType(&library) || FT_New_Face(library,argv[1],0,&face) ||
       FT_Set_Pixel_Sizes(face,0,32)) return 1;
    hb_font_t *font=hb_ft_font_create_referenced(face);
    hb_codepoint_t glyph=0;
    int ok=font && hb_font_get_nominal_glyph(font,'A',&glyph) && glyph &&
        shape(font,"office",HB_DIRECTION_LTR) &&
        shape(font,"\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85",HB_DIRECTION_RTL) &&
        vector(font,glyph,HB_VECTOR_FORMAT_SVG) && vector(font,glyph,HB_VECTOR_FORMAT_PDF) &&
        raster(font,glyph) && subset(hb_font_get_face(font));
    if(font) hb_font_destroy(font);
    FT_Done_Face(face); FT_Done_FreeType(library);
    return ok?0:2;
}
