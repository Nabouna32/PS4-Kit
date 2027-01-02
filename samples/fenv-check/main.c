// SPDX-License-Identifier: MIT
#include <fenv.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdbool.h>

#ifdef __clang__
#pragma STDC FENV_ACCESS ON
#endif

#ifdef __ORBIS__
#include <orbis/libkernel.h>
#ifndef BUILD_ID
#error BUILD_ID required
#endif
#else
#define BUILD_ID "host"
#endif

static void report(const char *fmt, ...)
{
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(line))
        return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stdout);
#endif
}

/* Calling through a volatile pointer and compiling with fenv-aware math
   prevents constant folding of nearbyint(1.5) under the default mode. */
static double (*volatile round_in_env)(double) = nearbyint;
static int check_round(int mode, double positive, double negative)
{
    const int set = fesetround(mode);
    const int current = fegetround();
    const int clear = feclearexcept(FE_ALL_EXCEPT);
    if (set || current != mode || clear) {
        report("FENV mode=%d set=%d current=%d clear=%d valid=0\n",
               mode, set, current, clear);
        return 0;
    }
    const double a = round_in_env(1.5), b = round_in_env(-1.5);
    const int flags = fetestexcept(FE_INEXACT);
    const int valid = a == positive && b == negative && flags == 0;
    report("FENV mode=%d set=%d current=%d clear=%d positive=%d negative=%d inexact=%d valid=%d\n",
           mode, set, current, clear, a == positive, b == negative, flags, valid);
    return valid;
}

/* Static storage is deliberate: even a failed join cannot leave the worker
   referencing a caller's stack. No busy loop, no priority/affinity changes. */
static struct {
    int saved, inherited, changed, rounded, restored, complete;
} worker_result;

static void *worker(void *unused)
{
    (void)unused;
    fenv_t original;
    worker_result.saved = fegetenv(&original);
    if (worker_result.saved)
        return NULL;
    worker_result.inherited = fegetround();
    worker_result.changed = fesetround(FE_UPWARD);
    if (!worker_result.changed && fegetround() == FE_UPWARD)
        worker_result.rounded = round_in_env(1.5) == 2.0 && round_in_env(-1.5) == -1.0;
    worker_result.restored = fesetenv(&original);
    worker_result.complete = 1;
    return NULL;
}

static int check_thread(void)
{
    if (fesetround(FE_DOWNWARD) || fegetround() != FE_DOWNWARD) {
        report("FENV thread parent_setup_failed valid=0\n");
        return 0;
    }
    pthread_t thread;
    const int create = pthread_create(&thread, NULL, worker, NULL);
    if (create) {
        report("FENV thread create=%d valid=0\n", create);
        return 0;
    }
    const int join = pthread_join(thread, NULL);
    if (join) {
        report("FENV thread join=%d valid=0\n", join);
        return 0;
    }
    const int parent = fegetround();
    const int valid = worker_result.complete && !worker_result.saved &&
        worker_result.inherited == FE_DOWNWARD && !worker_result.changed &&
        worker_result.rounded && !worker_result.restored && parent == FE_DOWNWARD;
    report("FENV thread inherited=%d changed=%d rounded=%d restored=%d parent=%d valid=%d\n",
           worker_result.inherited, worker_result.changed, worker_result.rounded,
           worker_result.restored, parent, valid);
    return valid;
}

int main(void)
{
    report("FENV BEGIN build=%s\n", BUILD_ID);
    fenv_t original, held;
    const int saved = fegetenv(&original);
    if (saved) {
        report("FENV save=%d no_mutation\nFENV END valid=0\n", saved);
        return 1;
    }
    const int mode = fegetround();
    const int flags = fetestexcept(FE_ALL_EXCEPT);
    const int hold = feholdexcept(&held);
    int valid = hold == 0;
    report("FENV hold=%d original_mode=%d original_flags=%d\n", hold, mode, flags);
    if (!hold) {
        valid &= check_round(FE_TONEAREST, 2.0, -2.0);
        valid &= check_round(FE_DOWNWARD, 1.0, -2.0);
        valid &= check_round(FE_UPWARD, 2.0, -1.0);
        valid &= check_round(FE_TOWARDZERO, 1.0, -1.0);
        valid &= check_thread();
    }
    const int restored = fesetenv(&original);
    const int mode_equal = fegetround() == mode;
    const int flags_equal = fetestexcept(FE_ALL_EXCEPT) == flags;
    valid &= !restored && mode_equal && flags_equal;
    report("FENV restore=%d mode_equal=%d flags_equal=%d\nFENV END valid=%d\n",
           restored, mode_equal, flags_equal, valid);
    return valid ? 0 : 1;
}
