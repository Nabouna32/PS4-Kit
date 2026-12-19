/* SPDX-License-Identifier: MIT */
/* Native EGL window diagnostic. Build/link here; hardware run is a separate gate. */
#define EGL_NO_X11 1
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <stdio.h>
#include "mesa_bridge.h"

#ifndef PROBE_BUILD_ID
#error "A qualified build identity is required"
#endif

static int fail(const char *stage)
{
    fprintf(stderr, "ORBIS_NATIVE_FAIL build=%s stage=%s egl=0x%x gl=0x%x\n",
            PROBE_BUILD_ID, stage, (unsigned)eglGetError(), (unsigned)glGetError());
    return 1;
}

int main(void)
{
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    int result = 1;
    printf("ORBIS_NATIVE_BEGIN build=%s\n", PROBE_BUILD_ID);

    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY)
        return fail("display");
    if (!eglInitialize(display, NULL, NULL))
        return fail("initialize");
    if (!eglBindAPI(EGL_OPENGL_ES_API)) {
        fail("bind");
        goto done;
    }
    const EGLint config_attrs[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_SAMPLES, 0, EGL_NONE
    };
    EGLConfig config = NULL;
    EGLint count = 0;
    if (!eglChooseConfig(display, config_attrs, &config, 1, &count) || count != 1) {
        fail("config");
        goto done;
    }
    surface = eglCreateWindowSurface(display, config,
                                     (EGLNativeWindowType)KP_MESA_NATIVE_WINDOW, NULL);
    if (surface == EGL_NO_SURFACE) {
        fail("window");
        goto done;
    }
    EGLint width = 0, height = 0;
    if (!eglQuerySurface(display, surface, EGL_WIDTH, &width) ||
        !eglQuerySurface(display, surface, EGL_HEIGHT, &height) ||
        width != (EGLint)KP_MESA_WIDTH || height != (EGLint)KP_MESA_HEIGHT) {
        fail("extent");
        goto done;
    }
    const EGLint ctx_attrs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctx_attrs);
    if (context == EGL_NO_CONTEXT ||
        !eglMakeCurrent(display, surface, surface, context) ||
        !eglSwapInterval(display, 1)) {
        fail("context");
        goto done;
    }
    glViewport(0, 0, width, height);
    for (unsigned frame = 0; frame < 9; ++frame) {
        glClearColor(frame % 3 == 0 ? 1.f : 0.f,
                     frame % 3 == 1 ? 1.f : 0.f,
                     frame % 3 == 2 ? 1.f : 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (glGetError() != GL_NO_ERROR || !eglSwapBuffers(display, surface)) {
            fail("swap");
            goto done;
        }
        printf("ORBIS_NATIVE_SWAP_RETURNED build=%s frame=%u\n", PROBE_BUILD_ID, frame);
    }
    result = 0;
done:
    if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT))
        result = fail("unbind");
    if (context != EGL_NO_CONTEXT && !eglDestroyContext(display, context))
        result = fail("destroy-context");
    if (surface != EGL_NO_SURFACE && !eglDestroySurface(display, surface))
        result = fail("destroy-surface");
    if (!eglTerminate(display))
        result = fail("terminate");
    if (result == 0)
        printf("ORBIS_NATIVE_END build=%s\n", PROBE_BUILD_ID);
    return result;
}
