/* SPDX-License-Identifier: MIT */
#include "presenter.h"
#include <limits.h>
#include <string.h>

static bool valid_backend(const struct kp_backend *ops)
{
    return ops && ops->open && ops->allocate && ops->register_buffers &&
           ops->status && ops->publish && ops->submit &&
           ops->unregister_buffers && ops->close && ops->release &&
           ops->monotonic_ns && ops->sleep_us;
}

static enum kp_result backend_error(struct kp_presenter *p,
                                    enum kp_operation op, int code)
{
    p->error = (struct kp_error){op, code};
    return KP_BACKEND;
}

static enum kp_result invalid_status(struct kp_presenter *p)
{
    p->poisoned = true;
    p->error = (struct kp_error){KP_OP_STATUS, KP_STATE};
    return KP_STATE;
}

static bool idle(const struct kp_status *s)
{
    return s->pending == 0 && s->gpu_pending == 0;
}

static bool same_flip(const struct kp_status *a, const struct kp_status *b)
{
    return a->count == b->count && a->serial == b->serial &&
           a->current == b->current;
}

static enum kp_result read_status(struct kp_presenter *p, struct kp_status *s)
{
    const int rc = p->ops->status(p->user, s);
    if (rc < 0)
        return backend_error(p, KP_OP_STATUS, rc);
    if (s->pending < 0 || s->gpu_pending < 0 || s->current < -1)
        return invalid_status(p);
    return KP_OK;
}

enum kp_result kp_start(struct kp_presenter *p, const struct kp_backend *ops,
                        void *user, uint32_t width, uint32_t height)
{
    const size_t row = (size_t)width * 4u;
    if (!p || p->ops || !valid_backend(ops) || !width || !height ||
        row / 4u != width || height > SIZE_MAX / row)
        return KP_INVALID;

    p->ops = ops;
    p->user = user;
    p->width = width;
    p->height = height;
    p->row_bytes = row;
    p->frame_bytes = p->row_bytes * height;
    p->current = -1;
    p->pending = -1;

    int rc = ops->open(user);
    if (rc < 0)
        return backend_error(p, KP_OP_OPEN, rc);
    p->opened = true;

    enum kp_result result = read_status(p, &p->observed);
    if (result != KP_OK)
        return result;
    /* Require an idle handle without a displayed buffer. Do not claim a
     * preexisting scanout, even outside our two slots. */
    if (!idle(&p->observed) || p->observed.current != -1)
        return invalid_status(p);

    p->allocation_attempted = true;
    rc = ops->allocate(user, p->frame_bytes, p->buffers);
    if (rc < 0)
        return backend_error(p, KP_OP_ALLOCATE, rc);
    if (!p->buffers[0] || !p->buffers[1] || p->buffers[0] == p->buffers[1])
        return backend_error(p, KP_OP_ALLOCATE, KP_STATE);

    /* Registration must not begin while a foreign flip appeared. */
    struct kp_status before_register;
    result = read_status(p, &before_register);
    if (result != KP_OK)
        return result;
    if (!idle(&before_register) || !same_flip(&p->observed, &before_register))
        return invalid_status(p);

    rc = ops->register_buffers(user, width, height, p->buffers);
    if (rc < 0) {
        p->registration_uncertain = true;
        p->poisoned = true;
        return backend_error(p, KP_OP_REGISTER, rc);
    }
    p->registered = true;
    p->error = (struct kp_error){KP_OP_NONE, 0};
    return KP_OK;
}

enum kp_result kp_poll(struct kp_presenter *p)
{
    if (!p || !p->registered || p->poisoned)
        return KP_STATE;
    struct kp_status s;
    enum kp_result result = read_status(p, &s);
    if (result != KP_OK)
        return result;

    if (p->pending >= 0 || p->blank_pending) {
        if (s.serial == p->pending_serial && s.current == p->pending &&
            p->observed.count != UINT64_MAX && s.count == p->observed.count + 1u) {
            if (!idle(&s))
                return KP_BUSY;
            p->current = p->pending;
            p->blank_pending = false;
            p->pending = -1;
            p->observed = s;
        } else if (same_flip(&s, &p->observed)) {
            /* No proof of completion, even if the driver says zero pending. */
            return KP_BUSY;
        } else {
            return invalid_status(p);
        }
    } else if (!same_flip(&s, &p->observed) || !idle(&s)) {
        return invalid_status(p);
    }

    p->error = (struct kp_error){KP_OP_NONE, 0};
    return KP_OK;
}

enum kp_result kp_wait_display(struct kp_presenter *p, uint64_t timeout_ns)
{
    if (!p || !p->registered || timeout_ns == UINT64_MAX)
        return KP_INVALID;
    uint64_t start;
    int rc = p->ops->monotonic_ns(p->user, &start);
    if (rc < 0)
        return backend_error(p, KP_OP_CLOCK, rc);

    uint64_t previous = start;
    for (;;) {
        enum kp_result result = kp_poll(p);
        if (result != KP_BUSY)
            return result;
        uint64_t now;
        rc = p->ops->monotonic_ns(p->user, &now);
        if (rc < 0)
            return backend_error(p, KP_OP_CLOCK, rc);
        if (now < previous)
            return backend_error(p, KP_OP_CLOCK, KP_STATE);
        const uint64_t elapsed = now - start;
        if (elapsed >= timeout_ns || timeout_ns - elapsed < 1000u) {
            p->error = (struct kp_error){KP_OP_DISPLAY_WAIT, KP_TIMEOUT};
            return KP_TIMEOUT;
        }
        const uint64_t remaining_us = (timeout_ns - elapsed) / 1000u;
        rc = p->ops->sleep_us(p->user,
                             (uint32_t)(remaining_us < 1000u ? remaining_us : 1000u));
        if (rc < 0)
            return backend_error(p, KP_OP_SLEEP, rc);
        rc = p->ops->monotonic_ns(p->user, &previous);
        if (rc < 0)
            return backend_error(p, KP_OP_CLOCK, rc);
        if (previous <= now)
            return backend_error(p, KP_OP_CLOCK, KP_STATE);
        if (previous - start >= timeout_ns) {
            p->error = (struct kp_error){KP_OP_DISPLAY_WAIT, KP_TIMEOUT};
            return KP_TIMEOUT;
        }
    }
}

void kp_timing_arm(struct kp_presenter *p)
{
    if (!p)
        return;
    p->timing = (struct kp_timing){0};
    p->timing_armed = p->registered;
}

static void timing_sample(struct kp_presenter *p, enum kp_timing_point point)
{
    if (!p->timing_armed)
        return;
    uint64_t now;
    if (p->ops->monotonic_ns(p->user, &now) < 0 ||
        (point > KP_T_GPU_BEGIN && now < p->timing.ns[point - 1])) {
        p->timing_armed = false;
        return;
    }
    p->timing.ns[point] = now;
}

bool kp_timing_take(struct kp_presenter *p, struct kp_timing *out)
{
    if (!p || !out || !p->registered || !p->timing_armed || p->poisoned ||
        p->pending >= 0 || p->timing.serial <= 0 ||
        p->observed.serial != p->timing.serial)
        return false;
    timing_sample(p, KP_T_CONFIRMED);
    if (!p->timing_armed)
        return false;
    *out = p->timing;
    p->timing_armed = false;
    return true;
}

enum kp_result kp_present(struct kp_presenter *p, const void *rgba,
                          size_t source_bytes, size_t source_pitch,
                          kp_wait_gpu wait_gpu, void *gpu_user, uint64_t timeout_ns)
{
    if (!p || !p->registered || p->poisoned || p->stopping)
        return KP_STATE;
    if (!rgba || !wait_gpu || timeout_ns == UINT64_MAX || source_pitch < p->row_bytes ||
        (p->height > 1 && source_pitch > (SIZE_MAX - p->row_bytes) / (p->height - 1)))
        return KP_INVALID;
    const size_t required = source_pitch * (p->height - 1) + p->row_bytes;
    const uintptr_t src_begin = (uintptr_t)rgba;
    if (source_bytes < required || required > UINTPTR_MAX - src_begin)
        return KP_INVALID;
    for (unsigned i = 0; i < KP_BUFFER_COUNT; ++i) {
        const uintptr_t dst_begin = (uintptr_t)p->buffers[i];
        if (p->frame_bytes > UINTPTR_MAX - dst_begin ||
            (src_begin < dst_begin + p->frame_bytes &&
             dst_begin < src_begin + required))
            return KP_INVALID;
    }

    enum kp_result result = kp_poll(p);
    if (result != KP_OK)
        return result;

    const int64_t previous = p->observed.serial > 0 ? p->observed.serial : 0;
    if (previous == INT64_MAX || p->observed.count == UINT64_MAX)
        return invalid_status(p);

    timing_sample(p, KP_T_GPU_BEGIN);
    const int rc = wait_gpu(gpu_user, timeout_ns);
    timing_sample(p, KP_T_GPU_END);
    if (rc != 0) {
        p->error = (struct kp_error){KP_OP_GPU_WAIT, rc};
        return rc > 0 ? KP_TIMEOUT : KP_GPU;
    }

    /* The display state may have changed during the GPU wait. */
    result = kp_poll(p);
    if (result != KP_OK)
        return result;

    const unsigned index = p->current == 0 ? 1u : 0u;
    const unsigned char *src = rgba;
    unsigned char *dst = p->buffers[index];
    const bool compact_rgba = source_pitch == p->row_bytes;
    timing_sample(p, KP_T_COPY_BEGIN);
    if (p->timing_armed)
        p->timing.compact_rgba = compact_rgba;
    if (compact_rgba) {
        memcpy(dst, src, p->frame_bytes);
    } else {
        for (uint32_t y = 0; y < p->height; ++y)
            memcpy(dst + (size_t)y * p->row_bytes,
                   src + (size_t)y * source_pitch, p->row_bytes);
    }

    timing_sample(p, KP_T_COPY_END);
    int native = p->ops->publish(p->user);
    if (native < 0)
        return backend_error(p, KP_OP_PUBLISH, native);

    /* Reserve the slot BEFORE the submit, so a failed submission cannot
     * cause it to be reused. No retry or different submission path. */
    p->pending = (int)index;
    p->pending_serial = previous + 1;
    native = p->ops->submit(p->user, index, p->pending_serial);
    if (native < 0) {
        p->poisoned = true;
        return backend_error(p, KP_OP_SUBMIT, native);
    }
    p->error = (struct kp_error){KP_OP_NONE, 0};
    timing_sample(p, KP_T_SUBMITTED);
    if (p->timing_armed)
        p->timing.serial = p->pending_serial;
    return KP_OK; /* Submitted, not displayed. */
}

enum kp_result kp_stop(struct kp_presenter *p)
{
    if (!p)
        return KP_INVALID;
    if (!p->ops)
        return KP_OK;
    p->stopping = true;
    /* Without a buffer-set identifier we cannot prove release. Retain the
     * one bounded allocation and keep the owner unavailable for reuse. */
    if (p->registration_uncertain)
        return KP_STATE;

    if (p->registered) {
        struct kp_status status;
        enum kp_result result = read_status(p, &status);
        if (result != KP_OK)
            return result;
        if (!idle(&status))
            return KP_BUSY;
        if (!p->poisoned) {
            result = kp_poll(p);
            if (result != KP_OK)
                return result;
        }
        /* An empty queue can still scan out the last registered buffer.
         * Submit the Orbis blank index once and verify it like any flip.
         * Never submit new work on a poisoned stream. */
        if (!p->poisoned && p->current >= 0) {
            if (p->observed.serial == INT64_MAX || p->observed.count == UINT64_MAX)
                return invalid_status(p);
            p->blank_pending = true;
            p->pending_serial = p->observed.serial + 1;
            const int blank = p->ops->submit(p->user, -1, p->pending_serial);
            if (blank < 0) {
                p->poisoned = true;
                return backend_error(p, KP_OP_SUBMIT, blank);
            }
            result = kp_wait_display(p, UINT64_C(250000000));
            if (result != KP_OK)
                return result;
        }
        /* Only successful deregistration is authority to release scanout
         * memory, even after an ambiguous submit. Never infer it from Close. */
        const int rc = p->ops->unregister_buffers(p->user);
        if (rc < 0)
            return backend_error(p, KP_OP_UNREGISTER, rc);
        p->registered = false;
    }
    if (p->opened) {
        const int rc = p->ops->close(p->user);
        if (rc < 0)
            return backend_error(p, KP_OP_CLOSE, rc);
        p->opened = false;
    }
    if (p->allocation_attempted) {
        const int rc = p->ops->release(p->user);
        if (rc < 0)
            return backend_error(p, KP_OP_RELEASE, rc);
        p->allocation_attempted = false;
    }
    memset(p, 0, sizeof(*p));
    return KP_OK;
}
