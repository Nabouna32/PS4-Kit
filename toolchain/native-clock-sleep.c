// SPDX-License-Identifier: MIT
// Replace the OpenOrbis clock_nanosleep stub that treats absolute dates
// as relative durations. No platform-specific privilege or raw syscall.
#include <errno.h>
#include <stdint.h>
#include <time.h>

typedef int (*clock_reader)(clockid_t, struct timespec *);
typedef int (*relative_sleeper)(const struct timespec *, struct timespec *);

static int clock_sleep(clockid_t clock, int flags, const struct timespec *req,
                       struct timespec *rem, clock_reader read_clock,
                       relative_sleeper sleep_relative)
{
    if (flags != 0 && flags != TIMER_ABSTIME)
        return EINVAL;
    if (clock == CLOCK_THREAD_CPUTIME_ID)
        return EINVAL;
    if (clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC)
        return ENOTSUP;
    if (!req)
        return EFAULT;
    if (req->tv_sec < 0 || req->tv_nsec < 0 || req->tv_nsec >= 1000000000L)
        return EINVAL;

    const int saved_errno = errno;
    int result = 0;
    if (flags == 0) {
        if (sleep_relative(req, rem) != 0)
            result = errno ? errno : EIO;
        errno = saved_errno;
        return result;
    }

    // Re-evaluate the absolute deadline against the same public clock.
    // Realtime can jump; bounded slices limit detection latency because
    // libkernel exposes relative nanosleep, not clock_nanosleep.
    const int64_t realtime_slice_ns = 100000000;
    const __int128 maximum_ns = (__int128)INT64_MAX * 1000000000;
    for (;;) {
        struct timespec now;
        if (read_clock(clock, &now) != 0) {
            result = errno ? errno : EIO;
            break;
        }
        if (now.tv_nsec < 0 || now.tv_nsec >= 1000000000L) {
            result = EIO;
            break;
        }
        __int128 ns = ((__int128)req->tv_sec - now.tv_sec) * 1000000000
                      + req->tv_nsec - now.tv_nsec;
        if (ns <= 0)
            break;
        if (clock == CLOCK_REALTIME && ns > realtime_slice_ns)
            ns = realtime_slice_ns;
        if (ns > maximum_ns)
            ns = maximum_ns;
        struct timespec relative = {
            .tv_sec = (time_t)(ns / 1000000000),
            .tv_nsec = (long)(ns % 1000000000)
        };
        // For absolute waits, POSIX leaves rem unmodified even on EINTR.
        if (sleep_relative(&relative, NULL) != 0) {
            result = errno ? errno : EIO;
            break;
        }
    }
    errno = saved_errno;
    return result;
}

#ifndef PS4_KIT_CLOCK_SLEEP_TEST
__attribute__((visibility("hidden")))
int __clock_nanosleep(clockid_t clock, int flags, const struct timespec *req,
                      struct timespec *rem)
{
    return clock_sleep(clock, flags, req, rem, clock_gettime, nanosleep);
}
extern __typeof(__clock_nanosleep) clock_nanosleep
    __attribute__((weak, alias("__clock_nanosleep"), visibility("default")));
#endif
