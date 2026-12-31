/* SPDX-License-Identifier: MIT */
/* Les doubles ne modélisent pas les ABI natives ; seule la logique du
 * pilote réellement inclus est exécutée sur l'hôte. */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef int SDL_bool;
typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef int16_t Sint16;
#define SDL_TRUE 1
#define SDL_FALSE 0
#define AUDIO_S16LSB 0x8010
#define SDL_LOG_CATEGORY_AUDIO 4
#define ORBIS_AUDIO_RATE 48000
#define ORBIS_AUDIO_GRAIN 256
#define ORBIS_AUDIO_CHANNELS 2
#define ORBIS_USER_SERVICE_USER_ID_SYSTEM 0xff
#define ORBIS_AUDIO_OUT_PORT_TYPE_MAIN 0
#define ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO 1
#define ORBIS_KERNEL_PRIO_FIFO_LOWEST 100
#define ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED (-201)
#define ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT (-202)

typedef struct { int priority; } OrbisUserServiceInitializeParams;
typedef struct { int freq, format, channels; Uint16 samples; unsigned size; Uint8 silence; } SDL_AudioSpec;
typedef struct SDL_PrivateAudioData { Uint8 *mixbuf; int grains; } SDL_PrivateAudioData;
typedef struct { SDL_AudioSpec spec; SDL_PrivateAudioData *hidden; int iscapture, shutdown, enabled; } SDL_AudioDevice;
#define _THIS SDL_AudioDevice *_this
typedef struct { int locked; } SDL_mutex;
typedef struct {
    int (*OpenDevice)(SDL_AudioDevice *, const char *);
    void (*PlayDevice)(SDL_AudioDevice *);
    void (*WaitDevice)(SDL_AudioDevice *);
    Uint8 *(*GetDeviceBuf)(SDL_AudioDevice *);
    void (*CloseDevice)(SDL_AudioDevice *);
    void (*Deinitialize)(void);
    SDL_bool HasCaptureSupport, OnlyHasDefaultOutputDevice, SupportsNonPow2Samples;
} SDL_AudioDriverImpl;
typedef struct { const char *name, *description; SDL_bool (*init)(SDL_AudioDriverImpl *); SDL_bool demand; } AudioBootStrap;

#define SDL_zero(x) memset(&(x), 0, sizeof(x))
#define SDL_calloc calloc
#define SDL_malloc malloc
#define SDL_free free
#define SDL_memset memset

static int errors, locks_held, disconnected;
static int user_rc, init_rc, open_rc = 19, volume_rc, output_rc, close_rc;
static int users, inits, opens, volumes, outputs, closes;

static int SDL_SetError(const char *format, ...)
{
    (void)format;
    ++errors;
    return -1;
}
static const char *SDL_GetError(void) { return "fixture error"; }
static int SDL_OutOfMemory(void) { return SDL_SetError("allocation"); }
static void SDL_LogDebug(int category, const char *format, ...)
{ assert(category == SDL_LOG_CATEGORY_AUDIO); (void)format; }
static void SDL_LogError(int category, const char *format, ...)
{ assert(category == SDL_LOG_CATEGORY_AUDIO); (void)format; ++errors; }
static int SDL_AtomicGet(const int *value) { return *value; }
static SDL_mutex *SDL_CreateMutex(void) { return calloc(1, sizeof(SDL_mutex)); }
static void SDL_DestroyMutex(SDL_mutex *m) { assert(m && !m->locked); free(m); }
static int SDL_LockMutex(SDL_mutex *m)
{
    assert(m && !m->locked);
    m->locked = 1;
    ++locks_held;
    return 0;
}
static int SDL_UnlockMutex(SDL_mutex *m)
{
    assert(m && m->locked);
    --locks_held;
    m->locked = 0;
    return 0;
}
static void SDL_CalculateAudioSpec(SDL_AudioSpec *spec)
{
    spec->size = spec->samples * spec->channels * sizeof(int16_t);
    spec->silence = 0;
}
static void SDL_OpenedAudioDeviceDisconnected(SDL_AudioDevice *device)
{
    assert(!locks_held);
    if (device->enabled && !device->shutdown) {
        ++disconnected;
        device->enabled = 0;
    }
}

static int32_t sceUserServiceInitialize(OrbisUserServiceInitializeParams *params)
{ assert(params->priority == ORBIS_KERNEL_PRIO_FIFO_LOWEST); ++users; return user_rc; }
static int32_t sceAudioOutInit(void) { ++inits; return init_rc; }
static int32_t sceAudioOutOpen(int user, int type, int index, uint32_t grain, uint32_t rate, uint32_t format)
{
    assert(user == ORBIS_USER_SERVICE_USER_ID_SYSTEM && type == ORBIS_AUDIO_OUT_PORT_TYPE_MAIN);
    assert(index == 0 && grain == 256 && rate == 48000 && format == ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
    ++opens;
    return open_rc;
}
static int32_t sceAudioOutSetVolume(int32_t handle, int32_t flag, int32_t *volume)
{
    assert(handle == open_rc && flag == 0xff);
    for (int i = 0; i < 8; ++i) assert(volume[i] == 32768);
    ++volumes;
    return volume_rc;
}
static int32_t sceAudioOutOutput(int32_t handle, const void *block)
{
    assert(handle == open_rc && block && locks_held == 1);
    ++outputs;
    return output_rc;
}
static int32_t sceAudioOutClose(int32_t handle)
{
    assert(handle == open_rc && locks_held == 1);
    ++closes;
    return close_rc;
}

// Inclusion exacte du fragment qui remplace le pilote SDL Orbis.
#include "sdl2-audio-orbis.inc"

static SDL_AudioDevice device(void)
{
    SDL_AudioDevice d = {0};
    d.spec.samples = 257;
    d.enabled = 1;
    return d;
}

int main(void)
{
    SDL_AudioDriverImpl driver = {0};
    assert(ORBISAUD_bootstrap.init(&driver));
    assert(!driver.HasCaptureSupport && driver.OnlyHasDefaultOutputDevice);
    SDL_AudioDevice d = device();
    d.iscapture = 1;
    assert(driver.OpenDevice(&d, NULL) < 0 && !d.hidden && !opens);

    d = device();
    user_rc = -7;
    assert(driver.OpenDevice(&d, NULL) < 0 && users == 1 && inits == 0);
    driver.CloseDevice(&d);
    assert(!d.hidden && !closes);
    d = device();
    user_rc = 0;
    init_rc = -8;
    assert(driver.OpenDevice(&d, NULL) < 0 && inits == 1 && !opens);
    driver.CloseDevice(&d);
    d = device();
    init_rc = 0;
    assert(driver.OpenDevice(&d, NULL) == 0);
    assert(d.spec.samples == 512 && d.spec.freq == 48000 && d.spec.channels == 2);
    assert(d.hidden && d.hidden->grains == 2 && opens == 1 && volumes == 1);

    SDL_AudioDevice other = device();
    assert(driver.OpenDevice(&other, NULL) < 0 && opens == 1);
    driver.CloseDevice(&other);
    assert(!other.hidden && !closes && ps4_kit_audio_port_is_owner(&audio_port, &d));

    driver.PlayDevice(&d);
    assert(outputs == 2);
    d.shutdown = 1;
    driver.PlayDevice(&d);
    assert(outputs == 2);
    d.shutdown = 0;
    output_rc = -9;
    driver.PlayDevice(&d);
    assert(outputs == 3 && disconnected == 1 && !d.enabled);
    driver.PlayDevice(&d);
    assert(outputs == 3 && disconnected == 1); // pas de rejeu sur handle en défaut
    driver.CloseDevice(&d);
    assert(!d.hidden && closes == 1 && audio_port.phase == PS4_KIT_PORT_CLOSED);

    d = device();
    volume_rc = -10;
    assert(driver.OpenDevice(&d, NULL) < 0 && opens == 2 && closes == 2);
    driver.CloseDevice(&d);
    assert(closes == 2 && !d.hidden);
    d = device();
    volume_rc = 0;
    output_rc = 0;
    assert(driver.OpenDevice(&d, NULL) == 0);
    driver.CloseDevice(&d);
    assert(opens == 3 && closes == 3);

    d = device();
    volume_rc = -11;
    close_rc = -12;
    assert(driver.OpenDevice(&d, NULL) < 0 && opens == 4 && closes == 4);
    assert(audio_port.phase == PS4_KIT_PORT_CLOSE_UNCERTAIN);
    driver.CloseDevice(&d);
    assert(closes == 4 && !d.hidden);
    driver.Deinitialize();
    assert(!port_mutex);
    driver = (SDL_AudioDriverImpl){0};
    assert(ORBISAUD_bootstrap.init(&driver));
    d = device();
    assert(driver.OpenDevice(&d, NULL) < 0 && opens == 4 && closes == 4);
    driver.CloseDevice(&d);
    driver.Deinitialize();
    assert(!locks_held && errors > 0);
    return 0;
}
