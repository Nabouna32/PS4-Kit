// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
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
    const int n=vsnprintf(line,sizeof line,fmt,ap);
    va_end(ap);
    if(n<0||(size_t)n>=sizeof line)return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0,line);
#else
    fputs(line,stdout);
#endif
}

static struct timespec add_ms(struct timespec t,long ms)
{
    t.tv_nsec+=ms*1000000L;
    t.tv_sec+=t.tv_nsec/1000000000L;
    t.tv_nsec%=1000000000L;
    return t;
}
static int64_t delta_ms(struct timespec start,struct timespec end)
{
    return ((int64_t)(end.tv_sec-start.tv_sec)*1000000000LL+end.tv_nsec-start.tv_nsec)/1000000;
}

/* Static storage prevents dangling worker state if join ever fails.
   The worker signals independently of the timed wait's clock.
   No priorities, affinity, external resources or privilege changes. */
struct case_state {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    bool fired,timeout_case;
    int delay_error,lock_error,signal_error,unlock_error;
};
static struct case_state states[4];

static void *signal_worker(void *arg)
{
    struct case_state *s=arg;
    struct timespec delay={0,s->timeout_case?400000000L:40000000L};
    while(nanosleep(&delay,&delay)!=0) {
        if(errno!=EINTR){s->delay_error=errno;break;}
    }
    s->lock_error=pthread_mutex_lock(&s->mutex);
    if(s->lock_error)return NULL;
    s->fired=true;
    s->signal_error=s->timeout_case?pthread_cond_broadcast(&s->cond):
                                     pthread_cond_signal(&s->cond);
    s->unlock_error=pthread_mutex_unlock(&s->mutex);
    return NULL;
}

static int check_case(unsigned index,const char *label,clockid_t clock,
                      const pthread_condattr_t *attr,bool timeout_case)
{
    struct case_state *s=&states[index];
    s->timeout_case=timeout_case;
    pthread_mutexattr_t mutex_attr;
    const int attr_init=pthread_mutexattr_init(&mutex_attr);
    if(attr_init){report("COND %s mutex_attr_init=%d valid=0\n",label,attr_init);return 0;}
    const int attr_type=pthread_mutexattr_settype(&mutex_attr,PTHREAD_MUTEX_ERRORCHECK);
    int rc=attr_type?attr_type:pthread_mutex_init(&s->mutex,&mutex_attr);
    const int attr_destroy=pthread_mutexattr_destroy(&mutex_attr);
    if(rc||attr_destroy) {
        const int cleanup=rc?0:pthread_mutex_destroy(&s->mutex);
        report("COND %s mutex_type=%d mutex_init=%d attr_destroy=%d cleanup=%d valid=0\n",
               label,attr_type,rc,attr_destroy,cleanup);
        return 0;
    }
    rc=pthread_cond_init(&s->cond,attr);
    if(rc) {
        const int destroy=pthread_mutex_destroy(&s->mutex);
        report("COND %s cond_init=%d mutex_destroy=%d valid=0\n",label,rc,destroy);
        return 0;
    }
    struct timespec absolute={0},start={0},end={0};
    int ready=pthread_mutex_lock(&s->mutex);
    int wait_rc=0,unlock=0,join=0,cond_destroy=0,mutex_destroy=0,clock_error=0,create=0;
    int64_t elapsed=-1;
    unsigned waits=0;
    bool predicate=false;
    pthread_t thread;
    if(!ready) {
        if(clock_gettime(clock,&absolute)!=0||clock_gettime(CLOCK_MONOTONIC,&start)!=0)
            clock_error=errno;
        if(!clock_error) {
            absolute=add_ms(absolute,timeout_case?60:1000);
            create=pthread_create(&thread,NULL,signal_worker,s);
            if(!create) {
                /* A returned zero may be a spurious wake. Never infer that
                   the predicate is true from the condition return value. */
                do {
                    ++waits;
                    wait_rc=pthread_cond_timedwait(&s->cond,&s->mutex,&absolute);
                } while(!wait_rc&&!s->fired&&waits<16);
                predicate=s->fired;
                if(clock_gettime(CLOCK_MONOTONIC,&end)!=0)clock_error=errno;
                else elapsed=delta_ms(start,end);
            }
        }
        unlock=pthread_mutex_unlock(&s->mutex);
        // Do not wait for a worker that may need a mutex whose unlock failed.
        // Its state is static; the program reports failure and exits.
        if(waits)join=unlock?ECANCELED:pthread_join(thread,NULL);
    }
    if(!join&&!unlock) {
        cond_destroy=pthread_cond_destroy(&s->cond);
        mutex_destroy=pthread_mutex_destroy(&s->mutex);
    }
    const bool expected=timeout_case?wait_rc==ETIMEDOUT&&!predicate&&elapsed>=45&&elapsed<900
                                    :wait_rc==0&&predicate&&elapsed>=10&&elapsed<1000;
    const bool valid=expected&&!ready&&!clock_error&&!create&&!unlock&&!join&&
        !cond_destroy&&!mutex_destroy&&!s->delay_error&&!s->lock_error&&
        !s->signal_error&&!s->unlock_error&&waits>0;
    report("COND %s rc=%d expected_rc=%d elapsed_ms=%lld predicate=%d waits=%u valid=%d\n",
           label,wait_rc,timeout_case?ETIMEDOUT:0,(long long)elapsed,predicate,waits,valid);
    report("COND %s lock=%d clock=%d create=%d unlock=%d join=%d cond_destroy=%d mutex_destroy=%d\n",
           label,ready,clock_error,create,unlock,join,cond_destroy,mutex_destroy);
    if(!join)
        report("COND %s worker_delay=%d worker_lock=%d worker_signal=%d worker_unlock=%d\n",
               label,s->delay_error,s->lock_error,s->signal_error,s->unlock_error);
    return valid;
}

int main(void)
{
    report("COND BEGIN build=%s\n",BUILD_ID);
    pthread_condattr_t attr;
    int init=pthread_condattr_init(&attr);
    if(init) {
        report("COND attr_init=%d END valid=0\n",init);
        return 1;
    }
    clockid_t clock=(clockid_t)-1;
    const int get=pthread_condattr_getclock(&attr,&clock);
    report("COND default_get=%d clock=%d expected=%d valid=%d\n",
           get,(int)clock,(int)CLOCK_REALTIME,!get&&clock==CLOCK_REALTIME);
    int valid=!get&&clock==CLOCK_REALTIME;
    // The default realtime contract is tested even if querying attributes
    // fails, with NULL attributes as prescribed by POSIX.
    valid &= check_case(0,"realtime_timeout",CLOCK_REALTIME,NULL,true);
    valid &= check_case(1,"realtime_signal",CLOCK_REALTIME,NULL,false);
    const int set=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
    clock=(clockid_t)-1;
    const int readback=pthread_condattr_getclock(&attr,&clock);
    const bool monotonic=!set&&!readback&&clock==CLOCK_MONOTONIC;
    report("COND monotonic_set=%d get=%d clock=%d expected=%d valid=%d\n",
           set,readback,(int)clock,(int)CLOCK_MONOTONIC,monotonic);
    if(monotonic) {
        valid &= check_case(2,"monotonic_timeout",CLOCK_MONOTONIC,&attr,true);
        valid &= check_case(3,"monotonic_signal",CLOCK_MONOTONIC,&attr,false);
    } else valid=0;
    const int destroy=pthread_condattr_destroy(&attr);
    valid &= destroy==0;
    report("COND END attr_destroy=%d valid=%d\n",destroy,valid);
    return valid?0:1;
}
