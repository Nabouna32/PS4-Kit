/* SPDX-License-Identifier: MIT */
/* Test exact SDL glue against bounded API doubles, not Mesa or firmware. */
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *EGLContext;
typedef void *EGLSurface;
typedef void *EGLDisplay;
typedef void *SDL_GLContext;
typedef int EGLBoolean;
typedef int SDL_bool;
#define SDL_TRUE 1
#define SDL_FALSE 0
#define EGL_NO_CONTEXT NULL
#define EGL_NO_SURFACE NULL
#define EGL_NO_DISPLAY NULL
#define EGL_DRAW 1
#define EGL_READ 2
#define SDL_LOG_CATEGORY_VIDEO 4
#define ORBIS_MAX_CONTEXTS 16

typedef struct { EGLSurface egl_surface; } SDL_WindowData;
typedef struct { void *driverdata; } SDL_Window;
typedef struct {
    EGLDisplay egl_display;
    EGLBoolean (*eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
    EGLBoolean (*eglDestroyContext)(EGLDisplay, EGLContext);
    EGLBoolean (*eglDestroySurface)(EGLDisplay, EGLSurface);
    EGLBoolean (*eglTerminate)(EGLDisplay);
    unsigned (*eglGetError)(void);
} SDL_EGL_Data;
typedef struct { SDL_EGL_Data *egl_data; SDL_bool gl_allow_no_surface; } SDL_VideoDevice;
#define _THIS SDL_VideoDevice *_this
static struct { SDL_GLContext context; SDL_Window *window; } orbis_contexts[ORBIS_MAX_CONTEXTS];
static SDL_Window *orbis_window;
static SDL_VideoDevice *device;
static EGLContext native_context, sdl_context;
static EGLSurface native_draw, native_read;
static int detach_rc=1, context_rc=1, surface_rc=1, terminate_rc=1, bind_rc=1;
static int detach_calls, context_calls, surface_calls, terminate_calls, unload_calls, logs, binding_calls;
static char error[256];
static int SDL_SetError(const char *fmt,...)
{
    va_list ap;va_start(ap,fmt);vsnprintf(error,sizeof(error),fmt,ap);va_end(ap);return -1;
}
static const char *SDL_GetError(void) { return error; }
static void SDL_LogError(int cat,const char *fmt,...) { assert(cat==SDL_LOG_CATEGORY_VIDEO);(void)fmt;++logs; }
#define SDL_free free
static EGLContext eglGetCurrentContext(void) { return native_context; }
static EGLSurface eglGetCurrentSurface(int kind) { return kind==EGL_DRAW ? native_draw : native_read; }
static SDL_GLContext SDL_GL_GetCurrentContext(void) { return sdl_context; }
static EGLBoolean make_current(EGLDisplay dpy,EGLSurface draw,EGLSurface read,EGLContext ctx)
{
    assert(dpy);
    if (!ctx) {
        assert(!draw && !read);++detach_calls;
        if (!detach_rc) return 0;
    } else {
        ++binding_calls;
        if (!bind_rc) return 0;
    }
    native_context=ctx;native_draw=draw;native_read=read;
    return 1;
}
static EGLBoolean destroy_context(EGLDisplay dpy,EGLContext ctx)
{ assert(dpy && ctx && native_context!=ctx);++context_calls;return context_rc; }
static EGLBoolean destroy_surface(EGLDisplay dpy,EGLSurface surf)
{ assert(dpy && surf && native_draw!=surf && native_read!=surf);++surface_calls;return surface_rc; }
static EGLBoolean terminate(EGLDisplay dpy)
{ assert(dpy && !native_context && !native_draw && !native_read);++terminate_calls;return terminate_rc; }
static unsigned get_error(void) { return 0x3002; }
static int SDL_EGL_MakeCurrent(_THIS,EGLSurface surf,SDL_GLContext ctx)
{
    assert(ctx);return make_current(_this->egl_data->egl_display,surf,surf,ctx) ? 0 : SDL_SetError("bind refused");
}
static int SDL_GL_MakeCurrent(SDL_Window *window,SDL_GLContext ctx);
static void SDL_EGL_UnloadLibrary(_THIS)
{
    assert(_this->egl_data && !_this->egl_data->egl_display);
    ++unload_calls;_this->egl_data=NULL;
}
#include "sdl2-egl-teardown.inc"
static int ORBIS_FindContext(SDL_GLContext ctx)
{
    for (int i=0;ctx && i<ORBIS_MAX_CONTEXTS;++i) {
        if (orbis_contexts[i].context==ctx) return i;
    }
    return -1;
}
static int SDL_GL_MakeCurrent(SDL_Window *window,SDL_GLContext ctx)
{
    if (sdl_context==ctx) return 0;
    if (ORBIS_GL_MakeCurrent(device,window,ctx)<0) return -1;
    sdl_context=ctx;return 0;
}

static int display_token,context_token,surface_token,second_context_token;
#define DISPLAY (&display_token)
#define CONTEXT (&context_token)
#define SURFACE (&surface_token)
#define SECOND (&second_context_token)
static SDL_EGL_Data egl;
static SDL_VideoDevice dev;
static SDL_Window window;
static void setup(void)
{
    /* Each scenario represents a separate process. */
    orbis_egl_quarantined=SDL_FALSE;
    memset(orbis_contexts,0,sizeof(orbis_contexts));
    egl=(SDL_EGL_Data){DISPLAY,make_current,destroy_context,destroy_surface,terminate,get_error};
    dev=(SDL_VideoDevice){&egl,SDL_FALSE};device=&dev;
    window.driverdata=calloc(1,sizeof(SDL_WindowData));
    assert(window.driverdata);((SDL_WindowData *)window.driverdata)->egl_surface=SURFACE;
    orbis_window=&window;
    orbis_contexts[0].context=CONTEXT;orbis_contexts[0].window=&window;
    sdl_context=native_context=CONTEXT;
    native_draw=native_read=SURFACE;
    detach_rc=context_rc=surface_rc=terminate_rc=bind_rc=1;
    detach_calls=context_calls=surface_calls=terminate_calls=unload_calls=logs=binding_calls=0;
    error[0]=0;
}
int main(void)
{
    setup();
    assert(ORBIS_GL_MakeCurrent(&dev,&window,SECOND)<0 && !binding_calls);
    ORBIS_GL_DeleteContext(&dev,CONTEXT);
    assert(detach_calls==1 && context_calls==1 && !sdl_context && !native_context);
    assert(!orbis_contexts[0].context);
    ORBIS_DestroyWindow(&dev,&window);
    assert(surface_calls==1 && !window.driverdata && !orbis_window);
    ORBIS_GL_UnloadLibrary(&dev);
    assert(terminate_calls==1 && unload_calls==1 && !orbis_egl_quarantined);
    ORBIS_GL_UnloadLibrary(&dev);assert(terminate_calls==1);

    setup();
    detach_rc=0;
    assert(ORBIS_GL_MakeCurrent(&dev,NULL,NULL)<0 && orbis_egl_quarantined);
    assert(strstr(error,"0x3002") && logs==1 && detach_calls==1);
    ORBIS_GL_DeleteContext(&dev,CONTEXT);assert(!context_calls && orbis_contexts[0].context);
    ORBIS_DestroyWindow(&dev,&window);
    assert(!surface_calls && !orbis_contexts[0].window && !window.driverdata);
    ORBIS_GL_UnloadLibrary(&dev);assert(!terminate_calls && unload_calls==1 && logs==1);

    setup();
    context_rc=0;
    ORBIS_DestroyWindow(&dev,&window);
    assert(detach_calls==1 && context_calls==1 && !surface_calls);
    assert(orbis_egl_quarantined && orbis_contexts[0].context==CONTEXT && !orbis_contexts[0].window);
    ORBIS_GL_UnloadLibrary(&dev);assert(!terminate_calls && unload_calls==1);

    setup();
    /* EGL direct binding and stale SDL TLS: still release the native binding. */
    sdl_context=NULL;
    surface_rc=0;
    ORBIS_DestroyWindow(&dev,&window);
    assert(detach_calls==1 && context_calls==1 && surface_calls==1 && orbis_egl_quarantined);
    ORBIS_GL_UnloadLibrary(&dev);assert(!terminate_calls && unload_calls==1);

    setup();
    ORBIS_DestroyWindow(&dev,&window);
    terminate_rc=0;
    ORBIS_GL_UnloadLibrary(&dev);
    assert(terminate_calls==1 && unload_calls==1 && orbis_egl_quarantined);
    assert(ORBIS_RequireEGL(&dev)<0 && terminate_calls==1);

    setup();
    /* Manual unload must not destroy resources still owned by the window. */
    ORBIS_GL_UnloadLibrary(&dev);
    assert(orbis_egl_quarantined && !terminate_calls && !context_calls && !surface_calls && unload_calls==1);
    ORBIS_DestroyWindow(&dev,&window);
    setup();
    SDL_OrbisEGLAbortContext(&dev,SECOND);
    assert(context_calls==1 && !orbis_egl_quarantined && native_context==CONTEXT);
    context_rc=0;
    SDL_OrbisEGLAbortContext(&dev,SECOND);
    assert(context_calls==2 && orbis_egl_quarantined && strstr(error,"0x3002"));
    SDL_OrbisEGLAbortContext(&dev,SECOND);
    assert(context_calls==2);
    ORBIS_DestroyWindow(&dev,&window);
    ORBIS_GL_UnloadLibrary(&dev);
    assert(!surface_calls && !terminate_calls);

    setup();
    free(window.driverdata);window.driverdata=NULL;orbis_window=NULL;
    memset(orbis_contexts,0,sizeof(orbis_contexts));
    native_context=sdl_context=NULL;native_draw=native_read=NULL;
    egl.egl_display=EGL_NO_DISPLAY;
    ORBIS_EGLAbortLoad(&dev);
    assert(unload_calls==1 && !terminate_calls && !orbis_egl_quarantined);
    assert(strstr(error,"eglGetDisplay") && strstr(error,"0x3002"));

    setup();
    free(window.driverdata);window.driverdata=NULL;orbis_window=NULL;
    memset(orbis_contexts,0,sizeof(orbis_contexts));
    native_context=sdl_context=NULL;native_draw=native_read=NULL;
    ORBIS_EGLAbortLoad(&dev);
    assert(unload_calls==1 && !terminate_calls && orbis_egl_quarantined);
    assert(strstr(error,"eglInitialize") && strstr(error,"0x3002"));
    return 0;
}
