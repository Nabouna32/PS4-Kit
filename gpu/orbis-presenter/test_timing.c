/* SPDX-License-Identifier: MIT */
#include "presenter.h"

#include <assert.h>
#include <string.h>

struct simulated {
    struct kp_status status;
    uint64_t clock;
    unsigned reads;
    bool clock_failure;
    bool backwards;
    int index;
    int64_t serial;
    unsigned char buffers[2][16];
};

static int open_ok(void *user) { (void)user; return 0; }
static int buffers(void *user, size_t bytes, void *out[KP_BUFFER_COUNT])
{
    struct simulated *d = user;
    assert(bytes == sizeof(d->buffers[0]));
    out[0] = d->buffers[0];
    out[1] = d->buffers[1];
    return 0;
}
static int reg(void *user, uint32_t width, uint32_t height, void *const slot[KP_BUFFER_COUNT])
{
    struct simulated *d = user;
    assert(width == 2 && height == 2 && slot[0] == d->buffers[0]);
    return 0;
}
static int status_(void *user, struct kp_status *out)
{
    *out = ((struct simulated *)user)->status;
    return 0;
}
static int publish(void *user) { ((struct simulated *)user)->clock += 600; return 0; }
static int submit(void *user, int index, int64_t serial)
{
    struct simulated *d = user;
    d->clock += 1000;
    d->index = index;
    d->serial = serial;
    return 0;
}
static int clock_(void *user, uint64_t *now)
{
    struct simulated *d = user;
    ++d->reads;
    if (d->clock_failure)
        return -1;
    d->clock += 100;
    *now = d->backwards && (d->reads & 1u) == 0 ? 1 : d->clock;
    return 0;
}
static int sleep_(void *user, uint32_t us) { ((struct simulated *)user)->clock += us * 1000u; return 0; }
static int gpu(void *user, uint64_t timeout)
{
    assert(timeout > 0);
    ((struct simulated *)user)->clock += 9000;
    return 0;
}
static void confirm(struct simulated *d, struct kp_presenter *p)
{
    d->clock += 10000;
    d->status = (struct kp_status){d->status.count + 1u, d->serial, d->index, 0, 0};
    assert(kp_poll(p) == KP_OK);
}

int main(void)
{
    const struct kp_backend ops = {
        open_ok, buffers, reg, status_, publish, submit, open_ok, open_ok, open_ok, clock_, sleep_};
    struct simulated d = {.status = {0, 0, -1, 0, 0}, .clock = 10000};
    struct kp_presenter p = {0};
    struct kp_timing t = {.serial = -1};
    unsigned char source[16];
    memset(source, 0x54, sizeof(source));
    assert(kp_start(&p, &ops, &d, 2, 2) == KP_OK);
    assert(kp_present(&p, source, sizeof(source), 8, gpu, &d, 100000) == KP_OK);
    confirm(&d, &p);
    assert(d.reads == 0 && !kp_timing_take(&p, &t) && t.serial == -1);

    kp_timing_arm(&p);
    assert(kp_present(&p, source, sizeof(source), 8, gpu, &d, 100000) == KP_OK);
    assert(!kp_timing_take(&p, &t) && t.serial == -1);
    confirm(&d, &p);
    assert(kp_timing_take(&p, &t) && t.serial == d.serial);
    assert(!kp_timing_take(&p, &t));
    assert(t.ns[KP_T_GPU_END] - t.ns[KP_T_GPU_BEGIN] == 9100);
    assert(t.ns[KP_T_COPY_BEGIN] >= t.ns[KP_T_GPU_END]);
    assert(t.ns[KP_T_COPY_END] - t.ns[KP_T_COPY_BEGIN] == 100);
    assert(t.ns[KP_T_SUBMITTED] - t.ns[KP_T_COPY_END] == 1700);
    assert(t.ns[KP_T_CONFIRMED] - t.ns[KP_T_SUBMITTED] == 10100);

    d.clock_failure = true;
    kp_timing_arm(&p);
    assert(kp_present(&p, source, sizeof(source), 8, gpu, &d, 100000) == KP_OK);
    confirm(&d, &p);
    assert(!kp_timing_take(&p, &t));
    assert(!p.poisoned && p.error.operation == KP_OP_NONE);

    d.clock_failure = false;
    d.backwards = true;
    d.reads = 0;
    kp_timing_arm(&p);
    assert(kp_present(&p, source, sizeof(source), 8, gpu, &d, 100000) == KP_OK);
    confirm(&d, &p);
    assert(!kp_timing_take(&p, &t));
    assert(!p.poisoned && p.error.operation == KP_OP_NONE);
}
