/* SPDX-License-Identifier: Zlib
 * Adaptation PS4 Kit pour le pilote SDL2 Orbis. Les paramètres du MAIN
 * restent ceux du port public ; le cycle de possession est celui du Kit.
 * Le succès natif ne prouve pas que le matériel a réellement libéré le port.
 */
#include "SDL_audio.h"
#include "SDL_error.h"
#include "SDL_log.h"
#include "SDL_mutex.h"
#include "../SDL_audio_c.h"
#include "../SDL_sysaudio.h"
#include "SDL_orbisaudio.h"

#include <orbis/AudioOut.h>
#include <orbis/UserService.h>
#include <ps4-kit/audio_port.h>

#define ORBIS_AUDIO_MAX_SAMPLES (ORBIS_AUDIO_GRAIN * 32)

static SDL_mutex *port_mutex;
static SDL_bool audio_service_ready;
static Ps4KitAudioPort audio_port = PS4_KIT_AUDIO_PORT_INITIALIZER;

static int32_t NativeOpen(void *context)
{
    (void)context;
    return sceAudioOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM,
                           ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0,
                           ORBIS_AUDIO_GRAIN, ORBIS_AUDIO_RATE,
                           ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
}

static int32_t NativeConfigure(void *context, int32_t handle)
{
    int32_t volume[8];
    int i;
    (void)context;
    for (i = 0; i < 8; ++i) {
        volume[i] = 32768;
    }
    return sceAudioOutSetVolume(handle, 0xFF, volume);
}

static int32_t NativeOutput(void *context, int32_t handle, const void *block)
{
    (void)context;
    return sceAudioOutOutput(handle, block);
}

static int32_t NativeClose(void *context, int32_t handle)
{
    (void)context;
    return sceAudioOutClose(handle);
}

static const Ps4KitAudioPortOps native = {
    NativeOpen, NativeConfigure, NativeOutput, NativeClose, NULL
};

static int EnsureService(void)
{
    OrbisUserServiceInitializeParams params;
    int32_t rc;

    if (audio_service_ready) {
        return 0;
    }
    SDL_zero(params);
    params.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    rc = sceUserServiceInitialize(&params);
    if (rc < 0 && rc != (int32_t)ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED) {
        return SDL_SetError("sceUserServiceInitialize failed: 0x%08x", (unsigned)rc);
    }
    rc = sceAudioOutInit();
    if (rc < 0 && rc != (int32_t)ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT) {
        return SDL_SetError("sceAudioOutInit failed: 0x%08x", (unsigned)rc);
    }
    audio_service_ready = SDL_TRUE;
    return 0;
}

static int ORBISAUD_OpenDevice(_THIS, const char *devname)
{
    int samples, rc;
    Ps4KitAudioPortResult result;
    int32_t native_error, close_error;
    (void)devname;

    if (_this->iscapture) {
        return SDL_SetError("Orbis audio capture is not supported");
    }

    _this->spec.freq = ORBIS_AUDIO_RATE;
    _this->spec.format = AUDIO_S16LSB;
    _this->spec.channels = ORBIS_AUDIO_CHANNELS;
    samples = _this->spec.samples;
    if (samples < ORBIS_AUDIO_GRAIN) {
        samples = ORBIS_AUDIO_GRAIN;
    } else if (samples > ORBIS_AUDIO_MAX_SAMPLES) {
        samples = ORBIS_AUDIO_MAX_SAMPLES;
    }
    samples = ((samples + ORBIS_AUDIO_GRAIN - 1) / ORBIS_AUDIO_GRAIN) * ORBIS_AUDIO_GRAIN;
    _this->spec.samples = (Uint16)samples;
    SDL_CalculateAudioSpec(&_this->spec);

    _this->hidden = (struct SDL_PrivateAudioData *)SDL_calloc(1, sizeof(*_this->hidden));
    if (!_this->hidden) {
        return SDL_OutOfMemory();
    }
    _this->hidden->grains = samples / ORBIS_AUDIO_GRAIN;
    _this->hidden->mixbuf = (Uint8 *)SDL_malloc(_this->spec.size);
    if (!_this->hidden->mixbuf) {
        return SDL_OutOfMemory();
    }
    SDL_memset(_this->hidden->mixbuf, _this->spec.silence, _this->spec.size);

    if (SDL_LockMutex(port_mutex) < 0) {
        return -1;
    }
    rc = EnsureService();
    if (rc < 0) {
        SDL_UnlockMutex(port_mutex);
        return rc;
    }
    result = ps4_kit_audio_port_open(&audio_port, _this, &native);
    native_error = audio_port.native_error;
    close_error = audio_port.close_error;
    SDL_UnlockMutex(port_mutex);

    if (result == PS4_KIT_PORT_INVALID) {
        return SDL_SetError("Orbis MAIN already owned or invalid state");
    }
    if (result != PS4_KIT_PORT_OK) {
        return SDL_SetError("Orbis audio open/configure failed (%d), native=0x%08x close=0x%08x",
                            (int)result, (unsigned)native_error, (unsigned)close_error);
    }
    SDL_LogDebug(SDL_LOG_CATEGORY_AUDIO, "Orbis MAIN: %d Hz S16 stereo, %d frames",
                 ORBIS_AUDIO_RATE, samples);
    return 0;
}

static void ORBISAUD_PlayDevice(_THIS)
{
    const int bytes_per_grain = ORBIS_AUDIO_GRAIN * ORBIS_AUDIO_CHANNELS * sizeof(Sint16);
    const Uint8 *buf = _this->hidden->mixbuf;
    int i;
    for (i = 0; i < _this->hidden->grains; ++i) {
        Ps4KitAudioPortResult result;
        int32_t error;
        if (SDL_AtomicGet(&_this->shutdown)) {
            return;
        }
        if (SDL_LockMutex(port_mutex) < 0) {
            SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Orbis audio mutex failed: %s", SDL_GetError());
            SDL_OpenedAudioDeviceDisconnected(_this);
            return;
        }
        result = ps4_kit_audio_port_output(&audio_port, _this, &native,
                                           buf + i * bytes_per_grain);
        error = audio_port.native_error;
        SDL_UnlockMutex(port_mutex);
        if (result != PS4_KIT_PORT_OK) {
            SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Orbis MAIN output stopped (%d), native=0x%08x",
                         (int)result, (unsigned)error);
            // SDL désactive le callback et émet au plus un événement de perte.
            // Aucun rejeu du bloc ni nouvelle soumission sur un handle en défaut.
            SDL_OpenedAudioDeviceDisconnected(_this);
            return;
        }
    }
}

static void ORBISAUD_WaitDevice(_THIS)
{
    (void)_this;
    /* La soumission native fournit la cadence ; après erreur SDL désactive le périphérique. */
}

static Uint8 *ORBISAUD_GetDeviceBuf(_THIS)
{
    return _this->hidden->mixbuf;
}

static void ORBISAUD_CloseDevice(_THIS)
{
    // SDL rejoint le thread audio avant ce callback, même après un échec d'ouverture.
    if (SDL_LockMutex(port_mutex) == 0) {
        if (ps4_kit_audio_port_is_owner(&audio_port, _this)) {
            const Ps4KitAudioPortResult result = ps4_kit_audio_port_close(&audio_port, _this, &native);
            const int32_t error = audio_port.close_error;
            SDL_UnlockMutex(port_mutex);
            if (result != PS4_KIT_PORT_OK) {
                SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Orbis MAIN close uncertain: 0x%08x",
                             (unsigned)error);
            } else {
                SDL_LogDebug(SDL_LOG_CATEGORY_AUDIO, "Orbis MAIN close returned 0x%08x",
                             (unsigned)error);
            }
        } else {
            // Le cleanup d'une ouverture en échec ne libère jamais le port d'un autre device.
            SDL_UnlockMutex(port_mutex);
        }
    } else {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Orbis audio close mutex failed: %s", SDL_GetError());
    }
    if (_this->hidden) {
        SDL_free(_this->hidden->mixbuf);
        SDL_free(_this->hidden);
        _this->hidden = NULL;
    }
}

static void ORBISAUD_Deinitialize(void)
{
    // Le core a fermé tous les devices. Ne pas rejouer une libération incertaine.
    SDL_DestroyMutex(port_mutex);
    port_mutex = NULL;
}

static SDL_bool ORBISAUD_Init(SDL_AudioDriverImpl *impl)
{
    port_mutex = SDL_CreateMutex();
    if (!port_mutex) {
        return SDL_FALSE;
    }
    impl->OpenDevice = ORBISAUD_OpenDevice;
    impl->PlayDevice = ORBISAUD_PlayDevice;
    impl->WaitDevice = ORBISAUD_WaitDevice;
    impl->GetDeviceBuf = ORBISAUD_GetDeviceBuf;
    impl->CloseDevice = ORBISAUD_CloseDevice;
    impl->Deinitialize = ORBISAUD_Deinitialize;
    impl->HasCaptureSupport = SDL_FALSE;
    impl->OnlyHasDefaultOutputDevice = SDL_TRUE;
    impl->SupportsNonPow2Samples = SDL_TRUE;
    return SDL_TRUE;
}

AudioBootStrap ORBISAUD_bootstrap = {
    "orbis", "PS4 sceAudioOut driver", ORBISAUD_Init, SDL_FALSE
};
