// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

// Une pile par session. Les dépendances sont ouvertes dans l’ordre du tableau.
typedef int32_t (*Ps4KitResourceOp)(void *);
typedef struct {
    Ps4KitResourceOp acquire, release;
    void *context;
} Ps4KitResource;

typedef enum {
    PS4_KIT_IDLE, PS4_KIT_RUNNING, PS4_KIT_SUSPENDED, PS4_KIT_CLOSED,
    PS4_KIT_TRANSITION, PS4_KIT_UNCERTAIN
} Ps4KitPhase;

typedef struct {
    const Ps4KitResource *resources;
    uint32_t count, owned;
    Ps4KitPhase phase;
    int32_t acquire_error, release_error;
} Ps4KitSession;

typedef enum {
    PS4_KIT_STARTED, PS4_KIT_INTERRUPTED, PS4_KIT_RESUMED,
    PS4_KIT_USER_CHANGED, PS4_KIT_STOPPED
} Ps4KitEvent;

// Prévalidation avant de muter la phase ou d'appeler une fermeture.
static inline int ps4_kit_detail_owned_valid(const Ps4KitSession *s)
{
    if (!s || !s->resources || !s->count || s->owned > s->count) return 0;
    for (uint32_t i = 0; i < s->owned; ++i)
        if (!s->resources[i].release) return 0;
    return 1;
}

// Une libération en échec interdit toute nouvelle tentative automatique.
static inline int ps4_kit_detail_release_session(Ps4KitSession *s, Ps4KitPhase next)
{
    if (!s || s->phase != PS4_KIT_TRANSITION) return 0;
    if (!ps4_kit_detail_owned_valid(s)) {
        s->phase = PS4_KIT_UNCERTAIN;
        return 0;
    }
    while (s->owned) {
        const Ps4KitResource *r = s->resources + s->owned - 1;
        s->release_error = r->release(r->context);
        if (s->release_error) {
            s->phase = PS4_KIT_UNCERTAIN;
            return 0;
        }
        --s->owned;
    }
    s->phase = next;
    return 1;
}

static inline int ps4_kit_transition(Ps4KitSession *s, Ps4KitEvent event)
{
    if (!s || s->phase == PS4_KIT_TRANSITION || s->phase == PS4_KIT_UNCERTAIN) return 0;
    if (!ps4_kit_detail_owned_valid(s)) return 0;
    switch (s->phase) {
    case PS4_KIT_RUNNING:
        if (s->owned != s->count) return 0;
        break;
    case PS4_KIT_IDLE:
    case PS4_KIT_SUSPENDED:
    case PS4_KIT_CLOSED:
        if (s->owned) return 0;
        break;
    default:
        return 0; // TRANSITION, UNCERTAIN ou phase non reconnue.
    }
    if (s->phase == PS4_KIT_CLOSED) return event == PS4_KIT_STOPPED;
    if (event == PS4_KIT_STOPPED || event == PS4_KIT_INTERRUPTED) {
        if (event == PS4_KIT_INTERRUPTED && s->phase == PS4_KIT_IDLE) return 0;
        s->phase = PS4_KIT_TRANSITION;
        return ps4_kit_detail_release_session(s, event == PS4_KIT_STOPPED ?
                                       PS4_KIT_CLOSED : PS4_KIT_SUSPENDED);
    }
    if (event == PS4_KIT_USER_CHANGED && s->phase == PS4_KIT_SUSPENDED)
        return 1; // La reprise consultera le contexte courant.
    if (s->phase == PS4_KIT_RUNNING &&
        (event == PS4_KIT_STARTED || event == PS4_KIT_RESUMED)) return 1;
    if (!((event == PS4_KIT_STARTED && s->phase == PS4_KIT_IDLE) ||
          (event == PS4_KIT_RESUMED && s->phase == PS4_KIT_SUSPENDED) ||
          (event == PS4_KIT_USER_CHANGED && s->phase == PS4_KIT_RUNNING)))
        return 0;
    for (uint32_t i = 0; i < s->count; ++i)
        if (!s->resources[i].acquire || !s->resources[i].release) return 0;
    Ps4KitPhase rollback = s->phase == PS4_KIT_IDLE ? PS4_KIT_IDLE : PS4_KIT_SUSPENDED;
    s->phase = PS4_KIT_TRANSITION;
    if (s->owned && !ps4_kit_detail_release_session(s, PS4_KIT_TRANSITION)) return 0;
    while (s->owned < s->count) {
        const Ps4KitResource *r = s->resources + s->owned;
        s->acquire_error = r->acquire(r->context);
        if (s->acquire_error) {
            ps4_kit_detail_release_session(s, rollback);
            return 0;
        }
        ++s->owned;
    }
    s->phase = PS4_KIT_RUNNING;
    return 1;
}
