/* SPDX-License-Identifier: MIT */
#include "ps4-kit/audio_port.h"
#include <assert.h>

typedef struct {
    int opens, configs, outputs, closes;
    int32_t open_rc, config_rc, output_rc, close_rc;
    const void *last_block;
} Mock;

static int32_t open_port(void *ctx)
{
    Mock *m = (Mock *)ctx;
    ++m->opens;
    return m->open_rc;
}
static int32_t configure_port(void *ctx, int32_t handle)
{
    Mock *m = (Mock *)ctx;
    assert(handle == m->open_rc);
    ++m->configs;
    return m->config_rc;
}
static int32_t output_port(void *ctx, int32_t handle, const void *block)
{
    Mock *m = (Mock *)ctx;
    assert(handle == m->open_rc);
    ++m->outputs;
    m->last_block = block;
    return m->output_rc;
}
static int32_t close_port(void *ctx, int32_t handle)
{
    Mock *m = (Mock *)ctx;
    assert(handle == m->open_rc);
    ++m->closes;
    return m->close_rc;
}

int main(void)
{
    int a = 1, b = 2, sample = 0;
    Mock m = {0, 0, 0, 0, 0, 0, 0, 0, NULL};
    Ps4KitAudioPort p = PS4_KIT_AUDIO_PORT_INITIALIZER;
    Ps4KitAudioPortOps ops = {open_port, configure_port, output_port, close_port, &m};

    assert(ps4_kit_audio_port_open(&p, NULL, &ops) == PS4_KIT_PORT_INVALID);
    assert(ps4_kit_audio_port_open(NULL, &a, &ops) == PS4_KIT_PORT_INVALID);
    assert(m.opens == 0);
    assert(ps4_kit_audio_port_open(&p, &a, &ops) == PS4_KIT_PORT_OK);
    assert(m.opens == 1 && m.configs == 1 && p.handle == 0);
    assert(ps4_kit_audio_port_is_owner(&p, &a));
    assert(ps4_kit_audio_port_open(&p, &b, &ops) == PS4_KIT_PORT_INVALID);
    assert(ps4_kit_audio_port_output(&p, &b, &ops, &sample) == PS4_KIT_PORT_INVALID);
    assert(ps4_kit_audio_port_close(&p, &b, &ops) == PS4_KIT_PORT_INVALID);
    assert(m.outputs == 0 && m.closes == 0 && m.opens == 1);
    assert(ps4_kit_audio_port_output(&p, &a, &ops, &sample) == PS4_KIT_PORT_OK);
    assert(m.outputs == 1 && m.last_block == &sample);
    m.output_rc = -13;
    assert(ps4_kit_audio_port_output(&p, &a, &ops, &sample) == PS4_KIT_PORT_NATIVE_FAILURE);
    assert(p.phase == PS4_KIT_PORT_OUTPUT_FAULT && p.native_error == -13);
    assert(ps4_kit_audio_port_output(&p, &a, &ops, &sample) == PS4_KIT_PORT_NATIVE_FAILURE);
    assert(m.outputs == 2);
    assert(ps4_kit_audio_port_close(&p, &a, &ops) == PS4_KIT_PORT_OK);
    assert(p.phase == PS4_KIT_PORT_CLOSED && p.handle == -1 && !p.owner);
    assert(ps4_kit_audio_port_close(&p, &a, &ops) == PS4_KIT_PORT_OK && m.closes == 1);

    m.open_rc = -20;
    assert(ps4_kit_audio_port_open(&p, &a, &ops) == PS4_KIT_PORT_NATIVE_FAILURE);
    assert(p.native_error == -20 && m.configs == 1 && m.closes == 1);
    m.open_rc = 7;
    m.config_rc = -21;
    assert(ps4_kit_audio_port_open(&p, &a, &ops) == PS4_KIT_PORT_NATIVE_FAILURE);
    assert(p.phase == PS4_KIT_PORT_CLOSED && p.native_error == -21 && m.closes == 2);
    m.config_rc = 0;
    m.output_rc = 0;
    assert(ps4_kit_audio_port_open(&p, &b, &ops) == PS4_KIT_PORT_OK);
    assert(ps4_kit_audio_port_output(&p, &b, &ops, NULL) == PS4_KIT_PORT_OK);
    m.close_rc = -22;
    assert(ps4_kit_audio_port_close(&p, &b, &ops) == PS4_KIT_PORT_UNCERTAIN);
    assert(p.phase == PS4_KIT_PORT_CLOSE_UNCERTAIN && p.close_error == -22 && !p.owner);
    assert(ps4_kit_audio_port_close(&p, &b, &ops) == PS4_KIT_PORT_UNCERTAIN);
    assert(ps4_kit_audio_port_open(&p, &a, &ops) == PS4_KIT_PORT_UNCERTAIN && m.closes == 3);

    Ps4KitAudioPort q = PS4_KIT_AUDIO_PORT_INITIALIZER;
    m.config_rc = -23;
    assert(ps4_kit_audio_port_open(&q, &a, &ops) == PS4_KIT_PORT_UNCERTAIN);
    assert(q.native_error == -23 && q.close_error == -22 && !q.owner && m.closes == 4);
    assert(ps4_kit_audio_port_open(&q, &a, &ops) == PS4_KIT_PORT_UNCERTAIN && m.closes == 4);

    Ps4KitAudioPort r = PS4_KIT_AUDIO_PORT_INITIALIZER;
    m.close_rc = 0;
    ops.configure = NULL;
    assert(ps4_kit_audio_port_open(&r, &a, &ops) == PS4_KIT_PORT_OK);
    assert(ps4_kit_audio_port_close(&r, &a, &ops) == PS4_KIT_PORT_OK);
    return 0;
}
