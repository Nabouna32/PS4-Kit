// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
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
    va_start(ap,fmt);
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
static int wait_ms(long ms)
{
    struct timespec delay={ms/1000,(ms%1000)*1000000L};
    while(nanosleep(&delay,&delay)!=0)
        if(errno!=EINTR)return errno;
    return 0;
}
static int typed_mutex(pthread_mutex_t *mutex,int type)
{
    pthread_mutexattr_t attr;
    int rc=pthread_mutexattr_init(&attr);
    if(rc)return rc;
    rc=pthread_mutexattr_settype(&attr,type);
    if(!rc)rc=pthread_mutex_init(mutex,&attr);
    const int destroy=pthread_mutexattr_destroy(&attr);
    if(!rc&&destroy) {
        const int cleanup=pthread_mutex_destroy(mutex);
        report("MUTEX attribute destroy=%d cleanup=%d valid=0\n",destroy,cleanup);
        return destroy;
    }
    return rc;
}

/* Static storage is retained if an anomalous join cannot complete.
   The main thread independently releases its mutex after a bounded wait. */
struct case_state {
    pthread_mutex_t mutex;
    bool expect_timeout;
    atomic_bool ready;
    int attempt,try_unlock,timed,timed_unlock,clock_error;
    int64_t elapsed;
};
static struct case_state states[2];

static void *contender(void *arg)
{
    struct case_state *s=arg;
    s->attempt=pthread_mutex_trylock(&s->mutex);
    if(!s->attempt)s->try_unlock=pthread_mutex_unlock(&s->mutex);
    if(s->try_unlock) {
        atomic_store_explicit(&s->ready,true,memory_order_release);
        return NULL;
    }
    struct timespec real,start,end;
    if(clock_gettime(CLOCK_REALTIME,&real)||clock_gettime(CLOCK_MONOTONIC,&start)) {
        s->clock_error=errno;
        atomic_store_explicit(&s->ready,true,memory_order_release);
        return NULL;
    }
    const struct timespec deadline=add_ms(real,s->expect_timeout?60:1000);
    atomic_store_explicit(&s->ready,true,memory_order_release);
    s->timed=pthread_mutex_timedlock(&s->mutex,&deadline);
    if(clock_gettime(CLOCK_MONOTONIC,&end))s->clock_error=errno;
    else s->elapsed=delta_ms(start,end);
    if(!s->timed)s->timed_unlock=pthread_mutex_unlock(&s->mutex);
    return NULL;
}

static int check_contention(unsigned index,bool expect_timeout)
{
    struct case_state *s=&states[index];
    const char *label=expect_timeout?"expires":"released";
    s->expect_timeout=expect_timeout;
    atomic_init(&s->ready,false);
    const int init=typed_mutex(&s->mutex,PTHREAD_MUTEX_NORMAL);
    if(init){report("MUTEX %s init=%d valid=0\n",label,init);return 0;}
    const int held=pthread_mutex_lock(&s->mutex);
    if(held){report("MUTEX %s lock=%d valid=0\n",label,held);pthread_mutex_destroy(&s->mutex);return 0;}
    pthread_t thread;
    const int create=pthread_create(&thread,NULL,contender,s);
    if(create) {
        const int unlocked=pthread_mutex_unlock(&s->mutex),destroy=pthread_mutex_destroy(&s->mutex);
        report("MUTEX %s create=%d unlock=%d destroy=%d valid=0\n",label,create,unlocked,destroy);
        return 0;
    }
    int guard=0;
    for(unsigned i=0;i<200&&!atomic_load_explicit(&s->ready,memory_order_acquire);++i)
        if((guard=wait_ms(5)))break;
    const bool ready=atomic_load_explicit(&s->ready,memory_order_acquire);
    if(ready&&!guard)guard=wait_ms(expect_timeout?350:60);
    const int unlocked=pthread_mutex_unlock(&s->mutex);
    if(unlocked){report("MUTEX %s guard_unlock=%d valid=0\n",label,unlocked);return 0;}
    const int join=pthread_join(thread,NULL);
    if(join){report("MUTEX %s join=%d valid=0\n",label,join);return 0;}
    const int destroy=pthread_mutex_destroy(&s->mutex);
    const bool valid=ready&&!guard&&!destroy&&!s->clock_error&&!s->try_unlock&&!s->timed_unlock&&
        s->attempt==EBUSY&&s->timed==(expect_timeout?ETIMEDOUT:0)&&
        s->elapsed>=40&&s->elapsed<=3000;
    report("MUTEX %s try=%d timed=%d ms=%lld ready=%d guard=%d destroy=%d valid=%d\n",
           label,s->attempt,s->timed,(long long)s->elapsed,ready,guard,destroy,valid);
    if(!valid)report("MUTEX %s clock=%d try_unlock=%d timed_unlock=%d\n",
                     label,s->clock_error,s->try_unlock,s->timed_unlock);
    return valid;
}

/* Every acquisition is paired with an unlock, including unexpected
   successes. Never unlock a mutex that this thread does not own. */
static int check_type(int type,const char *label)
{
    pthread_mutex_t mutex;
    const int init=typed_mutex(&mutex,type);
    if(init){report("MUTEX %s init=%d valid=0\n",label,init);return 0;}
    struct timespec past;
    if(clock_gettime(CLOCK_REALTIME,&past)) {
        report("MUTEX %s clock=%d valid=0\n",label,errno);
        pthread_mutex_destroy(&mutex);return 0;
    }
    --past.tv_sec;
    const int first=pthread_mutex_timedlock(&mutex,&past);
    int second=-1,second_unlock=0,first_unlock=0;
    if(!first) {
        if(type!=PTHREAD_MUTEX_NORMAL) {
            second=pthread_mutex_timedlock(&mutex,&past);
            if(!second)second_unlock=pthread_mutex_unlock(&mutex);
        }
        first_unlock=pthread_mutex_unlock(&mutex);
    }
    const int destroy=pthread_mutex_destroy(&mutex);
    const int expected=type==PTHREAD_MUTEX_NORMAL?-1:type==PTHREAD_MUTEX_RECURSIVE?0:EDEADLK;
    const bool valid=!first&&second==expected&&!second_unlock&&!first_unlock&&!destroy;
    report("MUTEX %s expired_free=%d self=%d unlock=%d/%d destroy=%d valid=%d\n",
           label,first,second,second_unlock,first_unlock,destroy,valid);
    return valid;
}

int main(void)
{
    report("MUTEX BEGIN build=%s expected_busy=%d expected_timeout=%d expected_deadlock=%d\n",
           BUILD_ID,EBUSY,ETIMEDOUT,EDEADLK);
    int valid=check_contention(0,true);
    valid&=check_contention(1,false);
    valid&=check_type(PTHREAD_MUTEX_NORMAL,"normal");
    valid&=check_type(PTHREAD_MUTEX_RECURSIVE,"recursive");
    valid&=check_type(PTHREAD_MUTEX_ERRORCHECK,"errorcheck");
    report("MUTEX END valid=%d\n",valid);
    return valid?0:1;
}
