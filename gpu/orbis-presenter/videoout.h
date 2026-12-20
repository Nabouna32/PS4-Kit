/* SPDX-License-Identifier: MIT */
#ifndef ORBIS_VIDEOOUT_H
#define ORBIS_VIDEOOUT_H
#include "presenter.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Single owner for the candidate, fixed 1080p RGBA8, FIFO. Callers must
 * serialize all calls; this interface must not coexist with another owner.
 * The copy baseline is for qualification, not a performance claim. */
enum kp_result kp_videoout_start(void);
enum kp_result kp_videoout_poll(void);
enum kp_result kp_videoout_wait(uint64_t timeout_ns);
enum kp_result kp_videoout_present(const void *rgba, size_t bytes, size_t pitch,
                                   kp_wait_gpu wait_gpu, void *gpu_user,
                                   uint64_t timeout_ns);
enum kp_result kp_videoout_stop(void);
struct kp_error kp_videoout_error(void);
void kp_videoout_timing_arm(void);
bool kp_videoout_timing_take(struct kp_timing *out);


#ifdef __cplusplus
}
#endif
#endif
