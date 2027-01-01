// SPDX-License-Identifier: MIT
#include <hb.h>
#include <hb-ot.h>
#include <hb-raster.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>

#ifdef __ORBIS__
#include <orbis/libkernel.h>
#ifndef BUILD_ID
#error BUILD_ID required
#endif
#endif

static void report(const char *fmt,...)
{
    char line[256];
    va_list ap;va_start(ap,fmt);
    int n=vsnprintf(line,sizeof(line),fmt,ap);
    va_end(ap);
    if(n<0 || (size_t)n>=sizeof(line)) return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0,line);
#else
    fputs(line,stdout);
#endif
}

typedef struct {
    const char *label;
    hb_codepoint_t codepoints[4];
    unsigned count;
    bool bitmap;
    bool colored;
} witness;

// The reference clapper is intentionally neutral, not a missing palette.
static const witness samples[]={
    {"clapper",{0x1f3ac},1,false,false},
    {"smile",{0x1f600},1,false,true},
    {"rocket",{0x1f680},1,false,true},
    {"technologist",{0x1f469,0x200d,0x1f4bb},3,false,true},
    {"flag-fr",{0x1f1eb,0x1f1f7},2,true,true},
};

static bool inspect(hb_font_t *font,const witness *item)
{
    hb_buffer_t *buffer=hb_buffer_create();
    hb_buffer_add_utf32(buffer,item->codepoints,(int)item->count,0,(int)item->count);
    hb_buffer_set_direction(buffer,HB_DIRECTION_LTR);
    hb_buffer_set_script(buffer,HB_SCRIPT_COMMON);
    hb_buffer_set_language(buffer,hb_language_from_string("und",-1));
    hb_shape(font,buffer,NULL,0);
    unsigned count=0;
    const hb_glyph_info_t *info=hb_buffer_get_glyph_infos(buffer,&count);
    bool ok=hb_buffer_allocation_successful(buffer) && count==1 && info && info[0].codepoint;
    hb_codepoint_t glyph=ok?info[0].codepoint:0;
    if(ok && item->bitmap) {
        hb_blob_t *png=hb_ot_color_glyph_reference_png(font,glyph);
        ok=hb_blob_get_length(png)>0;
        hb_blob_destroy(png);
    } else if(ok) ok=hb_ot_color_glyph_has_paint(hb_font_get_face(font),glyph);
    hb_glyph_extents_t bounds={0};
    hb_raster_paint_t *paint=NULL;
    hb_raster_image_t *image=NULL;
    if(ok && hb_font_get_glyph_extents(font,glyph,&bounds)) {
        paint=hb_raster_paint_create_or_fail();
        if(paint) {
            hb_raster_paint_set_scale_factor(paint,64.f,64.f);
            hb_raster_paint_set_foreground(paint,HB_COLOR(0,0,0,255));
            if(hb_raster_paint_set_glyph_extents(paint,&bounds)) {
                hb_raster_paint_glyph(paint,font,glyph);
                image=hb_raster_paint_render(paint);
            }
        }
    }
    hb_raster_extents_t ext={0};
    if(image) hb_raster_image_get_extents(image,&ext);
    const uint8_t *pixels=image?hb_raster_image_get_buffer(image):NULL;
    hb_position_t advance=ok?hb_font_get_glyph_h_advance(font,glyph):0;
    ok=ok && pixels && hb_raster_image_get_format(image)==HB_RASTER_FORMAT_BGRA32 &&
       ext.width>0 && ext.height>0 && ext.width<=512 && ext.height<=512 &&
       ext.stride>=ext.width*4 && ext.stride<=4096 && advance>0;
    unsigned alpha=0,partial=0,color=0,levels=0;
    bool seen[256]={0};
    if(ok) for(unsigned y=0;y<ext.height;y++) for(unsigned x=0;x<ext.width;x++) {
        const uint8_t *p=pixels+(size_t)y*ext.stride+x*4;
        if(p[0]>p[3] || p[1]>p[3] || p[2]>p[3]) ok=false;
        if(p[3]) {
            alpha++;
            if(p[0]!=p[1] || p[1]!=p[2]) color++;
            if(p[3]==255 && !seen[p[0]]) {seen[p[0]]=true;levels++;}
        }
        if(p[3]>0 && p[3]<255) partial++;
    }
    ok=ok && alpha>0 && partial>0 && (item->colored?color>0:color==0 && levels>1);
    report("COLOR-FONT %s glyph=%u format=%s size=%ux%u stride=%u origin=%d,%d advance=%d alpha=%u partial=%u colored=%u levels=%u %s\n",
           item->label,glyph,item->bitmap?"CBDT":"COLRv1",ext.width,ext.height,ext.stride,
           ext.x_origin,ext.y_origin,advance,alpha,partial,color,levels,ok?"PASS":"FAIL");
    if(image) hb_raster_image_destroy(image);
    if(paint) hb_raster_paint_destroy(paint);
    hb_buffer_destroy(buffer);
    return ok;
}

static hb_font_t *open_font(const char *path,bool bitmap)
{
    hb_blob_t *blob=hb_blob_create_from_file_or_fail(path);
    if(!blob) return NULL;
    hb_face_t *face=hb_face_create(blob,0);
    bool format=bitmap?hb_ot_color_has_png(face):hb_ot_color_has_paint(face);
    hb_font_t *font=format?hb_font_create(face):NULL;
    if(font) {
        hb_ot_font_set_funcs(font);
        hb_font_set_scale(font,48*64,48*64);
    }
    hb_face_destroy(face);
    hb_blob_destroy(blob);
    return font;
}

int main(int argc,char **argv)
{
#ifdef __ORBIS__
    report("COLOR-FONT BEGIN build=%s hb=%s\n",BUILD_ID,hb_version_string());
    const char *color=argc==3?argv[1]:"/app0/assets/NotoColorEmojiCompat.ttf";
    const char *flags=argc==3?argv[2]:"/app0/assets/NotoColorEmojiFlags.ttf";
    if(argc!=1 && argc!=3) return 2;
#else
    report("COLOR-FONT BEGIN hb=%s\n",hb_version_string());
    if(argc!=3) {report("COLOR-FONT usage: color-font-check COLOR_TTF FLAGS_TTF\n");return 2;}
    const char *color=argv[1], *flags=argv[2];
#endif
    hb_font_t *colr=open_font(color,false), *cbdt=open_font(flags,true);
    bool ok=colr && cbdt;
    if(!ok) report("COLOR-FONT source absente ou format incorrect\n");
    if(ok) for(unsigned i=0;i<sizeof(samples)/sizeof(samples[0]);i++) {
        bool pass=inspect(samples[i].bitmap?cbdt:colr,&samples[i]);
        if(!pass) ok=false;
    }
    if(colr) hb_font_destroy(colr);
    if(cbdt) hb_font_destroy(cbdt);
    report("COLOR-FONT END %s\n",ok?"PASS":"FAIL");
    return ok?0:1;
}
