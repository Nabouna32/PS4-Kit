// SPDX-License-Identifier: MIT
// Planche de qualification : uniquement des glyphes de la police fournie.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stb/stb_easy_font.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifdef __ORBIS__
#include <ps4-kit/window.h>
#include <ps4-kit/diagnostics.h>
#include <unistd.h>
#endif

namespace {
constexpr int W=1920,H=1080,Cols=12,Rows=12,CellW=150,CellH=82,Left=60,Top=62,Capacity=Cols*Rows;
using Frame=std::vector<uint8_t>;
void report(const char *text) {
#ifdef __ORBIS__
    PS4_KIT_TRACE(text);
    (void)text;
#else
    std::fputs(text,stdout);
#endif
}
void pixel(Frame &f,int x,int y,unsigned gray) {
    if(x<0||x>=W||y<0||y>=H) return;
    auto i=(size_t(y)*W+x)*4;
    for(unsigned c=0;c<3;++c) f[i+c]=uint8_t(gray);
}
void rect(Frame &f,int x,int y,int w,int h,unsigned gray) {
    for(int j=0;j<h;++j) for(int i=0;i<w;++i) pixel(f,x+i,y+j,gray);
}
void label(Frame &f,int x,int y,char *text,int scale=2) {
    // stb sert seulement aux légendes hexadécimales, pas aux icônes.
    alignas(float) std::array<unsigned char,16384> buf{};
    const int quads=stb_easy_font_print(0,0,text,nullptr,buf.data(),int(buf.size()));
    for(int n=0;n<quads;++n) {
        float minx=1e6f,miny=1e6f,maxx=-1e6f,maxy=-1e6f;
        for(int v=0;v<4;++v) {
            float px,py;
            std::memcpy(&px,buf.data()+(n*4+v)*16,4);
            std::memcpy(&py,buf.data()+(n*4+v)*16+4,4);
            minx=std::min(minx,px);maxx=std::max(maxx,px);
            miny=std::min(miny,py);maxy=std::max(maxy,py);
        }
        rect(f,x+int(minx*scale),y+int(miny*scale),
             int((maxx-minx)*scale),int((maxy-miny)*scale),240);
    }
}
bool bitmap(Frame &f,const FT_Bitmap &b,int cx,int cy,int maxw,int maxh) {
    if(!b.buffer||!b.width||!b.rows||b.width>unsigned(maxw)||b.rows>unsigned(maxh))
        return false;
    if(b.pixel_mode!=FT_PIXEL_MODE_GRAY && b.pixel_mode!=FT_PIXEL_MODE_MONO)
        return false;
    const int pitch=std::abs(b.pitch);
    if(pitch<int(b.pixel_mode==FT_PIXEL_MODE_MONO?(b.width+7)/8:b.width)) return false;
    const int x0=cx-int(b.width)/2,y0=cy-int(b.rows)/2;
    for(unsigned y=0;y<b.rows;++y) {
        const auto row=b.buffer+size_t(b.pitch<0?b.rows-1-y:y)*pitch;
        for(unsigned x=0;x<b.width;++x) {
            unsigned a=b.pixel_mode==FT_PIXEL_MODE_MONO?((row[x/8]&(0x80>>(x%8)))?255:0):
                       (b.num_grays>1?unsigned(row[x])*255/(b.num_grays-1):0);
            pixel(f,x0+int(x),y0+int(y),30u+(225u*std::min(a,255u)+127)/255);
        }
    }
    return true;
}
bool glyph(Frame &f,FT_Face face,FT_UInt index,int cx,int cy) {
    for(unsigned size : {44u,36u,28u,20u}) {
        if(FT_Set_Pixel_Sizes(face,0,size)||FT_Load_Glyph(face,index,FT_LOAD_RENDER)) return false;
        if(bitmap(f,face->glyph->bitmap,cx,cy,CellW-12,54)) return true;
    }
    return false;
}
GLuint shader(GLenum type,const char *src) {
    GLuint id=glCreateShader(type);
    if(!id)return 0;
    glShaderSource(id,1,&src,nullptr);glCompileShader(id);
    GLint ok=0;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);
    if(!ok){glDeleteShader(id);return 0;}
    return id;
}
bool failEgl(const char *step) {
    char text[96];std::snprintf(text,sizeof text,"FONTATLAS EGL failure step=%s error=0x%x\n",step,unsigned(eglGetError()));report(text);
    return false;
}
bool failGl(const char *step,GLenum error) {
    char text[96];std::snprintf(text,sizeof text,"FONTATLAS GL failure step=%s error=0x%x\n",step,unsigned(error));report(text);
    return false;
}
bool show(const Frame &frame) {
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(d==EGL_NO_DISPLAY)return failEgl("get-display");
    if(!eglInitialize(d,nullptr,nullptr))return failEgl("initialize");
    EGLConfig cfg;EGLint count=0;
#ifdef __ORBIS__
    constexpr EGLint kind=EGL_WINDOW_BIT;
#else
    constexpr EGLint kind=EGL_PBUFFER_BIT;
#endif
    const EGLint attr[]={EGL_SURFACE_TYPE,kind,EGL_RENDERABLE_TYPE,0x40,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
    const EGLint cv[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLSurface surface=EGL_NO_SURFACE;EGLContext context=EGL_NO_CONTEXT;
    GLuint program=0,tex=0,vs=0,fs=0;bool result=false;
    do {
        if(!eglBindAPI(EGL_OPENGL_ES_API)){failEgl("bind-api");break;}
        if(!eglChooseConfig(d,attr,&cfg,1,&count)||count<1){failEgl("choose-config");break;}
        // Même ordre que la présentation VLC qualifiée sur matériel.
        context=eglCreateContext(d,cfg,EGL_NO_CONTEXT,cv);
        if(context==EGL_NO_CONTEXT){failEgl("create-context");break;}
#ifdef __ORBIS__
        surface=eglCreateWindowSurface(d,cfg,(EGLNativeWindowType)KP_MESA_NATIVE_WINDOW,nullptr);
#else
        const EGLint size[]={EGL_WIDTH,W,EGL_HEIGHT,H,EGL_NONE};
        surface=eglCreatePbufferSurface(d,cfg,size);
#endif
        if(surface==EGL_NO_SURFACE){failEgl("create-surface");break;}
        if(!eglMakeCurrent(d,surface,surface,context)){failEgl("make-current");break;}
        if(!eglSwapInterval(d,1)){failEgl("swap-interval");break;}
        report("FONTATLAS EGL ready\n");
        vs=shader(GL_VERTEX_SHADER,R"(#version 300 es
out vec2 uv;
void main(){uv=vec2(gl_VertexID&1,gl_VertexID>>1);gl_Position=vec4(uv.x*2.-1.,1.-uv.y*2.,0.,1.);})");
        fs=shader(GL_FRAGMENT_SHADER,R"(#version 300 es
precision highp float;in vec2 uv;out vec4 color;uniform sampler2D tex;
void main(){color=texture(tex,uv);})");
        if(!vs||!fs){failGl("shader",glGetError());break;}
        program=glCreateProgram();glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);
        GLint linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);if(!linked){failGl("link",glGetError());break;}
        glUseProgram(program);glViewport(0,0,W,H);glActiveTexture(GL_TEXTURE0);glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,W,H,0,GL_RGBA,GL_UNSIGNED_BYTE,frame.data());
        glUniform1i(glGetUniformLocation(program,"tex"),0);glDrawArrays(GL_TRIANGLE_STRIP,0,4);glFinish();
        if(const auto error=glGetError();error!=GL_NO_ERROR){failGl("draw",error);break;}
#ifndef __ORBIS__
        // Comparer des pixels repères du framebuffer au tableau CPU.
        bool identical=true;
        for(int y : {20,Top,Top+6,Top+CellH/2,H-2}) for(int x : {1,Left,Left+5,Left+CellW/2,W-2}) {
            uint8_t sample[4]{};
            glReadPixels(x,H-1-y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,sample);
            if(!std::equal(sample,sample+4,frame.data()+(size_t(y)*W+x)*4))identical=false;
        }
        if(!identical)break;
#endif
        if(!eglSwapBuffers(d,surface)){failEgl("swap");break;}
        report("FONTATLAS READY\n");
#ifdef __ORBIS__
        // La planche reste visible, sans entrée automatique ni fichier.
        sleep(120);
#endif
        result=true;
    } while(false);
    if(tex)glDeleteTextures(1,&tex);
    if(program)glDeleteProgram(program);
    if(vs)glDeleteShader(vs);
    if(fs)glDeleteShader(fs);
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    if(context!=EGL_NO_CONTEXT)eglDestroyContext(d,context);
    if(surface!=EGL_NO_SURFACE)eglDestroySurface(d,surface);
    eglTerminate(d);return result;
}
}

#ifndef PS4_KIT_BUTTON_CANDIDATES
int main(int argc,char **argv) {
#ifdef __ORBIS__
    (void)argc;(void)argv;const char *path="/system/common/font2/PS4Icon.ttf";
#else
    if(argc!=2)return 64;
    const char *path=argv[1];
#endif
    report("FONTATLAS BEGIN read-only\n");
    FT_Library lib; if(FT_Init_FreeType(&lib)) {report("FONTATLAS END lib unavailable\n");return 1;}
    FT_Face face;if(FT_New_Face(lib,path,0,&face)){
        report("FONTATLAS END font unavailable\n");FT_Done_FreeType(lib);return 2;
    }
    if(FT_Select_Charmap(face,FT_ENCODING_UNICODE)&&FT_Select_Charmap(face,FT_ENCODING_MS_SYMBOL)){
        report("FONTATLAS END charmap unavailable\n");FT_Done_Face(face);FT_Done_FreeType(lib);return 3;
    }
    Frame f(size_t(W)*H*4,24);for(size_t i=3;i<f.size();i+=4)f[i]=255;
    char title[]="PS4Icon - planche native - U+code / index";
    label(f,Left,18,title,3);
    FT_UInt index=0;FT_ULong code=FT_Get_First_Char(face,&index);
    unsigned count=0,visible=0;char line[96];
    while(index&&count<Capacity){
        const int x=Left+int(count%Cols)*CellW,y=Top+int(count/Cols)*CellH;
        rect(f,x+1,y+1,CellW-2,CellH-2,30);
        const bool ok=glyph(f,face,index,x+CellW/2,y+30);
        visible+=ok;
        char text[24];std::snprintf(text,sizeof text,"%04lX/%u",code,index);
        label(f,x+(CellW-stb_easy_font_width(text)*2)/2,y+55,text);
        std::snprintf(line,sizeof line,"FONTATLAS U+%04lX index=%u rendered=%d\n",code,index,int(ok));report(line);
        ++count;code=FT_Get_Next_Char(face,code,&index);
    }
    if(!index && count<Capacity){
        const int x=Left+int(count%Cols)*CellW,y=Top+int(count/Cols)*CellH;
        rect(f,x+1,y+1,CellW-2,CellH-2,30);
        const bool ok=glyph(f,face,0,x+CellW/2,y+30);
        char text[]="NOTDEF/0";
        label(f,x+(CellW-stb_easy_font_width(text)*2)/2,y+55,text);
        std::snprintf(line,sizeof line,"FONTATLAS unmapped index=0 rendered=%d\n",int(ok));report(line);
    }
    std::snprintf(line,sizeof line,"FONTATLAS count=%u rendered=%u truncated=%d\n",count,visible,int(index!=0));report(line);
    FT_Done_Face(face);FT_Done_FreeType(lib);
    const bool success=visible>0&&show(f);report(success?"FONTATLAS END displayed\n":"FONTATLAS END unavailable\n");
    return success?0:4;
}

#else
// Hypothèse de charmap privée, non une table de correspondance.
// Ne lire que les polices ordinaires nommées ; aucune extraction ni autre droit.
int main(int argc,char **argv) {
#ifdef __ORBIS__
    (void)argc;(void)argv;
    const char *paths[] = {
        "/preinst/common/font/DFHEI5-SONY.ttf",
        "/preinst/common/font/SST-Roman.otf",
        "/preinst/common/font/SST-Bold.otf",
        "/preinst/common/font/SST-Light.otf",
        "/preinst/common/font/SST-Medium.otf",
        "/preinst/common/font/SSTJpPro-Regular.otf",
        "/preinst/common/font/SCE-RDC-R-JPN.otf",
        "/system/common/font2/SceWebKitSupplemental.otf",
        "/system/common/font2/PS4Icon.ttf"
    };
    const unsigned pathCount=sizeof(paths)/sizeof(paths[0]);
#else
    if(argc<2 || argc>10)return 64;
    const char *const *paths=argv+1;
    const unsigned pathCount=unsigned(argc-1);
#endif
    report("FONTBUTTONS BEGIN read-only candidates\n");
    FT_Library lib=nullptr;
    if(FT_Init_FreeType(&lib)){report("FONTBUTTONS END lib unavailable\n");return 1;}
    FT_Face best=nullptr;
    unsigned bestCount=0,bestFont=0;
    char line[180];
    for(unsigned f=0;f<pathCount;++f) {
        FT_Face face=nullptr;
        if(const auto error=FT_New_Face(lib,paths[f],0,&face);error!=0) {
            std::snprintf(line,sizeof line,"FONTBUTTONS font=%u open_error=%d\n",f,error);report(line);
            continue;
        }
        FT_CharMap chosen=nullptr;unsigned highest=0;
        for(auto encoding:{FT_ENCODING_UNICODE,FT_ENCODING_MS_SYMBOL}) {
            if(FT_Select_Charmap(face,encoding))continue;
            unsigned hits=0,mapped=0;
            if(FT_Set_Pixel_Sizes(face,0,44))continue;
            for(FT_ULong code=0xf880;code<=0xf8b6;++code) {
                const auto index=FT_Get_Char_Index(face,code);
                if(!index)continue;
                ++mapped;
                if(FT_Load_Glyph(face,index,FT_LOAD_RENDER))continue;
                const auto &b=face->glyph->bitmap;
                const bool valid=b.buffer && b.width && b.rows &&
                    b.width<=CellW-12 && b.rows<=54 &&
                    (b.pixel_mode==FT_PIXEL_MODE_GRAY || b.pixel_mode==FT_PIXEL_MODE_MONO);
                if(!valid)continue;
                ++hits;
                std::snprintf(line,sizeof line,"FONTBUTTONS font=%u U+%04lX index=%u rendered=1\n",f,code,index);report(line);
            }
            std::snprintf(line,sizeof line,"FONTBUTTONS font=%u encoding=%s mapped=%u rendered=%u\n",f,
                encoding==FT_ENCODING_UNICODE?"unicode":"symbol",mapped,hits);report(line);
            if(hits>highest){highest=hits;chosen=face->charmap;}
        }
        if(highest>bestCount && chosen && !FT_Set_Charmap(face,chosen)) {
            if(best)FT_Done_Face(best);
            best=face;bestCount=highest;bestFont=f;
        }else FT_Done_Face(face);
    }
    if(!best) {
        FT_Done_FreeType(lib);
        report("FONTBUTTONS END no visible candidates\n");
        return 2;
    }
    std::snprintf(line,sizeof line,"FONTBUTTONS selected font=%u rendered=%u\n",bestFont,bestCount);report(line);
    Frame frame(size_t(W)*H*4,24);for(size_t i=3;i<frame.size();i+=4)frame[i]=255;
    char title[80];std::snprintf(title,sizeof title,"Candidate button glyphs - font %u - U+code / index",bestFont);
    label(frame,Left,18,title,3);
    unsigned count=0;
    for(FT_ULong code=0xf880;code<=0xf8b6 && count<Capacity;++code,++count) {
        const int x=Left+int(count%Cols)*CellW,y=Top+int(count/Cols)*CellH;
        rect(frame,x+1,y+1,CellW-2,CellH-2,30);
        const auto index=FT_Get_Char_Index(best,code);
        const bool ok=index && glyph(frame,best,index,x+CellW/2,y+30);
        char text[24];std::snprintf(text,sizeof text,"%04lX/%u",code,index);
        label(frame,x+(CellW-stb_easy_font_width(text)*2)/2,y+55,text);
        std::snprintf(line,sizeof line,"FONTBUTTONS selected U+%04lX index=%u rendered=%d\n",code,index,int(ok));report(line);
    }
    FT_Done_Face(best);FT_Done_FreeType(lib);
    const bool success=show(frame);
    report(success?"FONTBUTTONS END displayed\n":"FONTBUTTONS END unavailable\n");
    return success?0:4;
}
#endif
