// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "p010.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Échec ligne %d : %s\n", __LINE__, #x); exit(1); } } while (0)
enum { W = 1920, H = 1080, CODED = 1088, STRIDE = 2048, N = 9 };

static uint64_t micros(clockid_t clock)
{
    struct timespec t;
    CHECK(clock_gettime(clock, &t) == 0);
    return (uint64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

static GLuint shader(GLenum type, const char *src)
{
    GLuint id = glCreateShader(type);
    glShaderSource(id, 1, &src, NULL);
    glCompileShader(id);
    GLint ok;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {0};
        glGetShaderInfoLog(id, sizeof(log), NULL, log);
        fprintf(stderr, "%s\n", log);
        exit(1);
    }
    return id;
}

static GLuint program(void)
{
    GLuint p = glCreateProgram();
    GLuint v = shader(GL_VERTEX_SHADER,
        "#version 300 es\nvoid main(){vec2 q=vec2((gl_VertexID<<1)&2,gl_VertexID&2);"
        "gl_Position=vec4(q*2.-1.,0.,1.);}");
    GLuint f = shader(GL_FRAGMENT_SHADER,
        "#version 300 es\nprecision highp float; precision highp int;"
        "uniform highp usampler2D luma,chroma; uniform int bits; out vec4 color;"
        "void main(){ivec2 q=ivec2(gl_FragCoord.xy);"
        "uvec3 raw=uvec3(texelFetch(luma,q,0).r,texelFetch(chroma,q/2,0).rg);"
        "vec3 yuv=vec3(raw>>uint(bits))/(bits==0?1.:4.);"
        "float y=(yuv.x-16.)/219.; vec2 c=(yuv.yz-128.)/224.;"
        "color=vec4(y+1.5748*c.y,y-.187324*c.x-.468124*c.y,y+1.8556*c.x,1.);}");
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    GLint ok;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    CHECK(ok);
    glDeleteShader(v);
    glDeleteShader(f);
    glUseProgram(p);
    glUniform1i(glGetUniformLocation(p, "chroma"), 1);
    return p;
}

static unsigned sample(int plane, int x, int row, int bytes)
{
    unsigned v = (unsigned)(x * 7 + row * 29 + plane * 43);
    return (plane ? 16 + v % 225 : 16 + v % 220) * (bytes == 1 ? 1 : 4)
           + (bytes == 1 ? 0 : v % 4);
}

static void generate(uint8_t *src, int bytes)
{
    memset(src, 0xee, STRIDE * CODED * 3 / 2 * bytes);
    for (int plane = 0; plane < 2; ++plane)
        for (int y = 0; y < (plane ? H / 2 : H); ++y)
            for (int x = 0; x < W; ++x) {
                unsigned v = sample(plane, x, y, bytes);
                size_t i = ((plane * CODED + y) * STRIDE + x) * bytes;
                if (bytes == 1) src[i] = (uint8_t)v;
                else {
                    src[i] = (uint8_t)(v << 6);
                    src[i + 1] = (uint8_t)(v >> 2);
                }
            }
}

static void verify(const uint8_t *pixels, int bytes)
{
    double scale = bytes == 1 ? 1 : 4;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            double l = (sample(0, x, y, bytes) / scale - 16) / 219;
            double u = (sample(1, x & ~1, y/2, bytes) / scale - 128) / 224;
            double v = (sample(1, x | 1, y/2, bytes) / scale - 128) / 224;
            double rgb[] = {l + 1.5748*v, l - .187324*u - .468124*v, l + 1.8556*u};
            for (int c = 0; c < 3; ++c) {
                int ref = rgb[c] < 0 ? 0 : rgb[c] > 1 ? 255 : (int)(rgb[c]*255 + .5);
                CHECK(abs((int)*pixels++ - ref) <= 1);
            }
            CHECK(*pixels++ == 255);
        }
}

static int complete(GLenum result)
{
    return result == GL_ALREADY_SIGNALED || result == GL_CONDITION_SATISFIED;
}

static int compare(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static uint64_t median(uint64_t *a)
{
    qsort(a, N, sizeof(*a), compare);
    return a[N/2];
}

static void measure(GLuint p, int bytes, int compact)
{
    size_t size = STRIDE * CODED * 3 / 2 * bytes, visible = W * H * 3 / 2 * bytes;
    uint8_t *src = malloc(size), *tmp = compact ? malloc(visible) : NULL;
    uint8_t *pixels = malloc(W * H * 4);
    CHECK(src && (!compact || tmp) && pixels);
    generate(src, bytes);
    struct ps4kit_nv12_input in[2];
    size_t step = STRIDE * bytes;
    CHECK((bytes == 1 ? ps4kit_nv12_view : ps4kit_p010_view)
          (W, H, src, size, step, CODED * step, step, in));
    GLuint tex[2];
    glGenTextures(2, tex);
    glUniform1i(glGetUniformLocation(p, "bits"), bytes == 1 ? 0 : 6);
    for (int i = 0; i < 2; ++i) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexStorage2D(GL_TEXTURE_2D, 1, bytes == 1 ? (i ? GL_RG8UI : GL_R8UI)
                       : (i ? GL_RG16UI : GL_R16UI), W >> i, H >> i);
    }
    uint64_t copy[N], upload[N], draw[N], total[N], cpu[N], gpu[N];
    int timer = strstr((const char *)glGetString(GL_EXTENSIONS), "GL_EXT_disjoint_timer_query") != NULL;
    PFNGLGETQUERYOBJECTUI64VEXTPROC result = NULL;
    GLuint query = 0;
    if (timer) {
        result = (PFNGLGETQUERYOBJECTUI64VEXTPROC)eglGetProcAddress("glGetQueryObjectui64vEXT");
        CHECK(result);
        glGenQueries(1, &query);
        GLint disjoint;
        glGetIntegerv(GL_GPU_DISJOINT_EXT, &disjoint);
    }
    for (int k = -2; k < N; ++k) {
        uint64_t thread = micros(CLOCK_THREAD_CPUTIME_ID);
        uint64_t start = micros(CLOCK_MONOTONIC);
        if (compact) {
            struct ps4kit_nv12_output out[2] = {
                {tmp, W*H*bytes, W*bytes}, {tmp + W*H*bytes, W*H*bytes/2, W*bytes}};
            CHECK((bytes == 1 ? ps4kit_nv12_copy : ps4kit_p010_copy)(W, H, in, out));
        }
        uint64_t copied = micros(CLOCK_MONOTONIC);
        for (int i = 0; i < 2; ++i) {
            glActiveTexture(GL_TEXTURE0 + i);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, (compact ? W : STRIDE) >> i);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W >> i, H >> i,
                            i ? GL_RG_INTEGER : GL_RED_INTEGER,
                            bytes == 1 ? GL_UNSIGNED_BYTE : GL_UNSIGNED_SHORT,
                            compact ? tmp + i*W*H*bytes : in[i].data);
        }
        uint64_t sent = micros(CLOCK_MONOTONIC);
        if (timer) glBeginQuery(GL_TIME_ELAPSED_EXT, query);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (timer) glEndQuery(GL_TIME_ELAPSED_EXT);
        GLsync sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        CHECK(sync);
        CHECK(complete(glClientWaitSync(sync, GL_SYNC_FLUSH_COMMANDS_BIT, 2000000000ULL)));
        uint64_t done = micros(CLOCK_MONOTONIC);
        uint64_t used = micros(CLOCK_THREAD_CPUTIME_ID) - thread;
        glDeleteSync(sync);
        if (timer) {
            GLuint64 ns;
            GLint disjoint;
            result(query, GL_QUERY_RESULT, &ns);
            glGetIntegerv(GL_GPU_DISJOINT_EXT, &disjoint);
            CHECK(!disjoint);
            if (k >= 0) gpu[k] = ns / 1000;
        }
        CHECK(glGetError() == GL_NO_ERROR);
        if (k >= 0) {
            cpu[k] = used;
            copy[k] = copied-start;
            upload[k] = sent-copied;
            draw[k] = done-sent;
            total[k] = done-start;
        }
    }
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    CHECK(glGetError() == GL_NO_ERROR);
    verify(pixels, bytes);
    printf("%s %s source=%zu extra=%zu textures=%zu copy=%llu upload=%llu draw_wait=%llu total=%llu us\n",
           bytes == 1 ? "NV12" : "P010", compact ? "compact" : "stride",
           size, compact ? visible : 0, visible, (unsigned long long)median(copy),
           (unsigned long long)median(upload), (unsigned long long)median(draw),
           (unsigned long long)median(total));
    printf("thread_us=%llu ", (unsigned long long)median(cpu));
    if (timer) {
        printf("draw_timer_us=%llu\n", (unsigned long long)median(gpu));
        glDeleteQueries(1, &query);
    } else puts("draw_timer=unavailable");
    glDeleteTextures(2, tex);
    free(src);
    free(tmp);
    free(pixels);
}

int main(void)
{
    CHECK(!complete(GL_TIMEOUT_EXPIRED) && !complete(GL_WAIT_FAILED));
    EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(eglInitialize(d, NULL, NULL));
    EGLint cfg[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig c;
    EGLint count;
    CHECK(eglChooseConfig(d, cfg, &c, 1, &count) && count == 1);
    EGLint dims[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE};
    EGLint attr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(d, c, dims);
    EGLContext ctx = eglCreateContext(d, c, EGL_NO_CONTEXT, attr);
    CHECK(surface != EGL_NO_SURFACE && ctx != EGL_NO_CONTEXT && eglMakeCurrent(d, surface, surface, ctx));
    printf("%s / %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    glDisable(GL_DITHER);
    glViewport(0, 0, W, H);
    GLuint p = program();
    int reverse = getenv("PS4_KIT_STRIDE_FIRST") != NULL;
    for (int bytes = 1; bytes <= 2; ++bytes)
        for (int i = 0; i <= 1; ++i) measure(p, bytes, reverse ? i : 1-i);
    glDeleteProgram(p);
    CHECK(eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
    CHECK(eglDestroyContext(d, ctx) && eglDestroySurface(d, surface) && eglTerminate(d));
    return 0;
}
