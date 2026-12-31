/* SPDX-License-Identifier: Zlib */
/* PS4 Kit: the SDL callbacks are void on deletion. Preserve the native
 * ownership result separately, report errors, and never reuse an ambiguous
 * surface or context. This is a process-local failure latch, not DRM or a
 * claim that EGL_TRUE proves the physical scanout was freed. */
static SDL_bool orbis_egl_quarantined = SDL_FALSE;
static int ORBIS_FindContext(SDL_GLContext context);

static int ORBIS_EGLQuarantine(_THIS, const char *operation, SDL_bool native_failure)
{
    if (!orbis_egl_quarantined) {
        orbis_egl_quarantined = SDL_TRUE;
        if (native_failure && _this->egl_data && _this->egl_data->eglGetError) {
            SDL_SetError("orbis: %s failed (EGL 0x%04x); graphics quarantined",
                         operation, (unsigned)_this->egl_data->eglGetError());
        } else {
            SDL_SetError("orbis: %s; graphics quarantined", operation);
        }
        SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "%s", SDL_GetError());
        return -1;
    }
    return SDL_SetError("orbis: graphics ownership uncertain; restart the process");
}

static int ORBIS_RequireEGL(_THIS)
{
    if (orbis_egl_quarantined) {
        return SDL_SetError("orbis: graphics ownership uncertain; restart the process");
    }
    if (!_this->egl_data || _this->egl_data->egl_display == EGL_NO_DISPLAY) {
        return SDL_SetError("orbis: EGL is not initialized");
    }
    return 0;
}

/* A failed setup may still have allocated SDL metadata, or leave
 * native initialization uncertain. The former can be freed; for the
 * latter do not retry an unproven partial device lifecycle. */
static void ORBIS_EGLAbortLoad(_THIS)
{
    if (!_this->egl_data) {
        return;
    }
    if (_this->egl_data->egl_display != EGL_NO_DISPLAY) {
        ORBIS_EGLQuarantine(_this, "eglInitialize", SDL_TRUE);
    } else if (_this->egl_data->eglGetError) {
        SDL_SetError("orbis: eglGetDisplay failed (EGL 0x%04x)",
                     (unsigned)_this->egl_data->eglGetError());
    }
    _this->egl_data->egl_display = EGL_NO_DISPLAY;
    SDL_EGL_UnloadLibrary(_this);
}

/* SDL's common helper created a native context before the binding failed.
 * It must not silently forget the result of the cleanup. */
void SDL_OrbisEGLAbortContext(_THIS, EGLContext context)
{
    if (!context || ORBIS_RequireEGL(_this) < 0) {
        ORBIS_EGLQuarantine(_this, "partially created context without usable EGL", SDL_FALSE);
        return;
    }
    if (!_this->egl_data->eglDestroyContext(_this->egl_data->egl_display, context)) {
        ORBIS_EGLQuarantine(_this, "eglDestroyContext after failed creation", SDL_TRUE);
    }
}

static int ORBIS_EGLDetach(_THIS)
{
    if (ORBIS_RequireEGL(_this) < 0) {
        return -1;
    }
    /* SDL_EGL_MakeCurrent ignores eglMakeCurrent's result on the unbind
     * path. Use the actual result so SDL core updates TLS only on success. */
    if (!_this->egl_data->eglMakeCurrent(_this->egl_data->egl_display,
                                         EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
        return ORBIS_EGLQuarantine(_this, "eglMakeCurrent detach", SDL_TRUE);
    }
    return 0;
}

static int ORBIS_GL_MakeCurrent(_THIS, SDL_Window *window, SDL_GLContext context)
{
    EGLSurface surface = EGL_NO_SURFACE;
    if (ORBIS_RequireEGL(_this) < 0) {
        return -1;
    }
    if (!context) {
        return ORBIS_EGLDetach(_this);
    }
    if (ORBIS_FindContext(context) < 0) {
        return SDL_SetError("orbis: GL context is not tracked");
    }
    if (window) {
        SDL_WindowData *data = (SDL_WindowData *)window->driverdata;
        if (!data || data->egl_surface == EGL_NO_SURFACE) {
            return SDL_SetError("orbis: window has no EGL surface");
        }
        surface = data->egl_surface;
    } else if (!_this->gl_allow_no_surface) {
        return SDL_SetError("orbis: surfaceless context is not available");
    }
    return SDL_EGL_MakeCurrent(_this, surface, context);
}

/* Release the actual binding on this thread, keeping the core's own TLS in
 * sync where it has a current context. SDL callers must release contexts
 * on any other thread before destroying their window. */
static int ORBIS_UnbindCurrent(_THIS)
{
    if (SDL_GL_GetCurrentContext()) {
        if (SDL_GL_MakeCurrent(NULL, NULL) < 0) {
            return orbis_egl_quarantined ? -1 :
                ORBIS_EGLQuarantine(_this, "SDL GL detach refused", SDL_FALSE);
        }
    }
    if (eglGetCurrentContext() != EGL_NO_CONTEXT ||
        eglGetCurrentSurface(EGL_DRAW) != EGL_NO_SURFACE ||
        eglGetCurrentSurface(EGL_READ) != EGL_NO_SURFACE) {
        return ORBIS_EGLDetach(_this);
    }
    return 0;
}

static void ORBIS_GL_DeleteContext(_THIS, SDL_GLContext context)
{
    const int index = ORBIS_FindContext(context);
    if (index < 0) {
        SDL_SetError("orbis: GL context is not tracked");
        return;
    }
    if (ORBIS_RequireEGL(_this) < 0) {
        ORBIS_EGLQuarantine(_this, "tracked context without usable EGL", SDL_FALSE);
        return;
    }
    if ((eglGetCurrentContext() == (EGLContext)context ||
         SDL_GL_GetCurrentContext() == context) && ORBIS_UnbindCurrent(_this) < 0) {
        return;
    }
    if (!_this->egl_data->eglDestroyContext(_this->egl_data->egl_display, (EGLContext)context)) {
        ORBIS_EGLQuarantine(_this, "eglDestroyContext", SDL_TRUE);
        return;
    }
    orbis_contexts[index].context = NULL;
    orbis_contexts[index].window = NULL;
}

static void ORBIS_DestroyWindow(_THIS, SDL_Window *window)
{
    SDL_WindowData *data = (SDL_WindowData *)window->driverdata;
    int i;
    for (i = 0; i < ORBIS_MAX_CONTEXTS; ++i) {
        SDL_GLContext context = orbis_contexts[i].context;
        if (context && orbis_contexts[i].window == window) {
            if (!orbis_egl_quarantined) {
                ORBIS_GL_DeleteContext(_this, context);
            }
            /* SDL still frees the window. Retain the uncertain context
             * handle, but not a pointer to the soon-invalid SDL_Window. */
            orbis_contexts[i].window = NULL;
        }
    }

    if (data) {
        if (data->egl_surface != EGL_NO_SURFACE && !orbis_egl_quarantined) {
            if (ORBIS_RequireEGL(_this) < 0) {
                ORBIS_EGLQuarantine(_this, "tracked surface without usable EGL", SDL_FALSE);
            } else {
                if (eglGetCurrentSurface(EGL_DRAW) == data->egl_surface ||
                    eglGetCurrentSurface(EGL_READ) == data->egl_surface) {
                    ORBIS_UnbindCurrent(_this);
                }
                if (!orbis_egl_quarantined &&
                    !_this->egl_data->eglDestroySurface(_this->egl_data->egl_display, data->egl_surface)) {
                    ORBIS_EGLQuarantine(_this, "eglDestroySurface", SDL_TRUE);
                }
            }
        }
        SDL_free(data);
        window->driverdata = NULL;
    }
    if (orbis_window == window) {
        orbis_window = NULL;
    }
}

static void ORBIS_GL_UnloadLibrary(_THIS)
{
    int i;
    if (!_this->egl_data) {
        return;
    }
    if (!orbis_egl_quarantined) {
        for (i = 0; i < ORBIS_MAX_CONTEXTS; ++i) {
            if (orbis_contexts[i].context) {
                ORBIS_EGLQuarantine(_this, "EGL unload with live contexts", SDL_FALSE);
                break;
            }
        }
        if (orbis_window && orbis_window->driverdata &&
            ((SDL_WindowData *)orbis_window->driverdata)->egl_surface != EGL_NO_SURFACE) {
            ORBIS_EGLQuarantine(_this, "EGL unload with live surface", SDL_FALSE);
        }
        if (!orbis_egl_quarantined && _this->egl_data->egl_display != EGL_NO_DISPLAY) {
            if (eglGetCurrentContext() != EGL_NO_CONTEXT ||
                eglGetCurrentSurface(EGL_DRAW) != EGL_NO_SURFACE ||
                eglGetCurrentSurface(EGL_READ) != EGL_NO_SURFACE) {
                ORBIS_EGLQuarantine(_this, "EGL unload with current binding", SDL_FALSE);
            } else if (!_this->egl_data->eglTerminate(_this->egl_data->egl_display)) {
                ORBIS_EGLQuarantine(_this, "eglTerminate", SDL_TRUE);
            }
        }
    }
    /* Direct EGL termination above has a checked result. SDL's generic
     * cleanup releases bookkeeping only; no second eglTerminate, including
     * in the quarantined case where native resources must not be reused. */
    _this->egl_data->egl_display = EGL_NO_DISPLAY;
    SDL_EGL_UnloadLibrary(_this);
}
