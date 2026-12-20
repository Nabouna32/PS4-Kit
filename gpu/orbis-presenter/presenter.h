/* SPDX-License-Identifier: MIT */
#ifndef ORBIS_PRESENTER_H
#define ORBIS_PRESENTER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { KP_BUFFER_COUNT = 2 };
enum kp_result {
    KP_OK = 0, KP_BUSY = 1, KP_TIMEOUT = 2,
    KP_INVALID = -1, KP_BACKEND = -2, KP_STATE = -3, KP_GPU = -4
};

enum kp_operation {
    KP_OP_NONE, KP_OP_OPEN, KP_OP_ALLOCATE, KP_OP_REGISTER, KP_OP_STATUS,
    KP_OP_GPU_WAIT, KP_OP_PUBLISH, KP_OP_SUBMIT, KP_OP_UNREGISTER,
    KP_OP_CLOSE, KP_OP_RELEASE, KP_OP_CLOCK, KP_OP_SLEEP, KP_OP_DISPLAY_WAIT
};

struct kp_status {
    uint64_t count;
    int64_t serial;
    int32_t current, pending, gpu_pending;
};

enum kp_timing_point {
    KP_T_GPU_BEGIN, KP_T_GPU_END, KP_T_COPY_BEGIN, KP_T_COPY_END,
    KP_T_SUBMITTED, KP_T_CONFIRMED, KP_T_COUNT
};

/* Host-observed boundaries, not hardware timestamps. */
struct kp_timing {
    uint64_t ns[KP_T_COUNT];
    int64_t serial;
    bool compact_rgba;
};

struct kp_error {
    enum kp_operation operation;
    int code;
};

/* A negative native return is an error. Operations which allocate resources
 * must retain enough state for release() even if only partially successful.
 * A failed register/submit may be ambiguous: never assume no ownership. */
struct kp_backend {
    int (*open)(void *);
    int (*allocate)(void *, size_t frame_bytes, void *buffers[KP_BUFFER_COUNT]);
    int (*register_buffers)(void *, uint32_t width, uint32_t height,
                            void *const buffers[KP_BUFFER_COUNT]);
    int (*status)(void *, struct kp_status *);
    int (*publish)(void *);
    int (*submit)(void *, int index, int64_t serial);
    int (*unregister_buffers)(void *);
    int (*close)(void *);
    int (*release)(void *);
    int (*monotonic_ns)(void *, uint64_t *);
    int (*sleep_us)(void *, uint32_t);
};

/* Return zero only after GPU completion. Positive means timeout/not ready,
 * negative means failure. The implementation must honor timeout_ns. */
typedef int (*kp_wait_gpu)(void *, uint64_t timeout_ns);

/* Zero-initialize once. All operations must be externally serialized.
 * Never overwrite an owner with a failed teardown. */
struct kp_presenter {
    const struct kp_backend *ops;
    void *user;
    uint32_t width, height;
    size_t row_bytes, frame_bytes;
    void *buffers[KP_BUFFER_COUNT];
    bool opened, allocation_attempted, registered, registration_uncertain;
    bool poisoned, stopping, blank_pending;
    struct kp_status observed;
    int current, pending;
    int64_t pending_serial;
    struct kp_error error;
    struct kp_timing timing;
    bool timing_armed;
};

enum kp_result kp_start(struct kp_presenter *, const struct kp_backend *,
                        void *, uint32_t width, uint32_t height);
enum kp_result kp_poll(struct kp_presenter *);
/* Finite display wait. Timeout never changes image ownership. */
enum kp_result kp_wait_display(struct kp_presenter *, uint64_t timeout_ns);
enum kp_result kp_present(struct kp_presenter *, const void *rgba,
                          size_t source_bytes, size_t source_pitch,
                          kp_wait_gpu, void *gpu_user, uint64_t timeout_ns);
/* Nonblocking drain. KP_BUSY means retry after a confirmed display event.
 * Never closes or frees a registered buffer when unregistration fails. */
enum kp_result kp_stop(struct kp_presenter *);
/* Optional: no effect on swapchain state or return codes. */
void kp_timing_arm(struct kp_presenter *);
bool kp_timing_take(struct kp_presenter *, struct kp_timing *);


#ifdef __cplusplus
}
#endif
#endif
