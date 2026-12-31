// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>

// Politique générique de possession d'un port audio natif. L'appelant
// sérialise les opérations et choisit les paramètres de l'API native.
// Aucun résultat de lecture/audio physique ne se déduit d'un code de retour.
typedef enum {
    PS4_KIT_PORT_CLOSED, PS4_KIT_PORT_READY, PS4_KIT_PORT_OUTPUT_FAULT,
    PS4_KIT_PORT_CLOSE_UNCERTAIN
} Ps4KitAudioPortPhase;

typedef enum {
    PS4_KIT_PORT_OK = 0, PS4_KIT_PORT_INVALID = -1,
    PS4_KIT_PORT_NATIVE_FAILURE = -2, PS4_KIT_PORT_UNCERTAIN = -3
} Ps4KitAudioPortResult;

typedef struct {
    Ps4KitAudioPortPhase phase;
    const void *owner;
    int32_t handle;
    int32_t native_error;
    int32_t close_error;
} Ps4KitAudioPort;

#define PS4_KIT_AUDIO_PORT_INITIALIZER { PS4_KIT_PORT_CLOSED, NULL, -1, 0, 0 }

typedef struct {
    int32_t (*open)(void *context);
    int32_t (*configure)(void *context, int32_t handle); // facultatif
    int32_t (*output)(void *context, int32_t handle, const void *block);
    int32_t (*close)(void *context, int32_t handle);
    void *context;
} Ps4KitAudioPortOps;

static inline int ps4_kit_audio_port_is_owner(const Ps4KitAudioPort *port,
                                              const void *owner)
{
    return port && owner && port->owner == owner && port->handle >= 0 &&
           (port->phase == PS4_KIT_PORT_READY || port->phase == PS4_KIT_PORT_OUTPUT_FAULT);
}

static inline Ps4KitAudioPortResult ps4_kit_detail_audio_port_release_native(
    Ps4KitAudioPort *port, const Ps4KitAudioPortOps *ops)
{
    if (!port || !ops || !ops->close || port->handle < 0 ||
        port->phase == PS4_KIT_PORT_CLOSE_UNCERTAIN)
        return PS4_KIT_PORT_INVALID;
    port->close_error = ops->close(ops->context, port->handle);
    // Même si la libération échoue, l'ancien propriétaire peut disparaître.
    // Ne jamais réutiliser ce handle ni tenter un second close implicite.
    port->owner = NULL;
    if (port->close_error < 0) {
        port->phase = PS4_KIT_PORT_CLOSE_UNCERTAIN;
        return PS4_KIT_PORT_UNCERTAIN;
    }
    port->phase = PS4_KIT_PORT_CLOSED;
    port->handle = -1;
    return PS4_KIT_PORT_OK;
}

static inline Ps4KitAudioPortResult ps4_kit_audio_port_open(
    Ps4KitAudioPort *port, const void *owner, const Ps4KitAudioPortOps *ops)
{
    if (!port || !owner || !ops || !ops->open || !ops->output || !ops->close)
        return PS4_KIT_PORT_INVALID;
    if (port->phase == PS4_KIT_PORT_CLOSE_UNCERTAIN)
        return PS4_KIT_PORT_UNCERTAIN;
    if (port->phase != PS4_KIT_PORT_CLOSED || port->owner || port->handle != -1)
        return PS4_KIT_PORT_INVALID;
    const int32_t handle = ops->open(ops->context);
    port->native_error = 0;
    port->close_error = 0;
    if (handle < 0) {
        port->native_error = handle;
        return PS4_KIT_PORT_NATIVE_FAILURE;
    }
    port->handle = handle;
    // Le port n'est pas annoncé utilisable avant configuration complète.
    if (ops->configure) {
        const int32_t rc = ops->configure(ops->context, handle);
        if (rc < 0) {
            port->native_error = rc;
            const Ps4KitAudioPortResult released = ps4_kit_detail_audio_port_release_native(port, ops);
            return released == PS4_KIT_PORT_OK ? PS4_KIT_PORT_NATIVE_FAILURE : released;
        }
    }
    port->owner = owner;
    port->phase = PS4_KIT_PORT_READY;
    return PS4_KIT_PORT_OK;
}

// block est celui choisi par l'appelant, y compris NULL si son API native
// documente une opération de vidage. Aucun envoi implicite ou répété.
static inline Ps4KitAudioPortResult ps4_kit_audio_port_output(
    Ps4KitAudioPort *port, const void *owner, const Ps4KitAudioPortOps *ops,
    const void *block)
{
    if (!port || !ops || !ops->output)
        return PS4_KIT_PORT_INVALID;
    if (port->phase == PS4_KIT_PORT_CLOSE_UNCERTAIN)
        return PS4_KIT_PORT_UNCERTAIN;
    if (!ps4_kit_audio_port_is_owner(port, owner))
        return PS4_KIT_PORT_INVALID;
    if (port->phase == PS4_KIT_PORT_OUTPUT_FAULT)
        return PS4_KIT_PORT_NATIVE_FAILURE;
    const int32_t rc = ops->output(ops->context, port->handle, block);
    if (rc < 0) {
        port->native_error = rc;
        port->phase = PS4_KIT_PORT_OUTPUT_FAULT;
        return PS4_KIT_PORT_NATIVE_FAILURE;
    }
    return PS4_KIT_PORT_OK;
}

static inline Ps4KitAudioPortResult ps4_kit_audio_port_close(
    Ps4KitAudioPort *port, const void *owner, const Ps4KitAudioPortOps *ops)
{
    if (!port || !owner || !ops || !ops->close)
        return PS4_KIT_PORT_INVALID;
    if (port->phase == PS4_KIT_PORT_CLOSE_UNCERTAIN)
        return PS4_KIT_PORT_UNCERTAIN;
    if (port->phase == PS4_KIT_PORT_CLOSED && !port->owner && port->handle == -1)
        return PS4_KIT_PORT_OK;
    if (!ps4_kit_audio_port_is_owner(port, owner))
        return PS4_KIT_PORT_INVALID;
    return ps4_kit_detail_audio_port_release_native(port, ops);
}
