// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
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

/* Static storage is retained in the event of a failing join. The main
   thread owns the tested lock until its independently scheduled release. */
struct case_state {
    pthread_rwlock_t lock;
    bool writer;
    atomic_bool ready;
    int first,second,first_unlock,second_unlock,timed,timed_unlock,clock_error;
    int64_t elapsed;
};
static struct case_state states[2];

static void *contender(void *arg)
{
    struct case_state *s=arg;
    s->first=pthread_rwlock_tryrdlock(&s->lock);
    if(!s->first)s->first_unlock=pthread_rwlock_unlock(&s->lock);
    s->second=pthread_rwlock_trywrlock(&s->lock);
    if(!s->second)s->second_unlock=pthread_rwlock_unlock(&s->lock);
    if(s->first_unlock||s->second_unlock){atomic_store_explicit(&s->ready,true,memory_order_release);return NULL;}
    struct timespec realtime,start,end;
    if(clock_gettime(CLOCK_REALTIME,&realtime)||clock_gettime(CLOCK_MONOTONIC,&start)) {
        s->clock_error=errno;
        atomic_store_explicit(&s->ready,true,memory_order_release);
        return NULL;
    }
    const struct timespec deadline=add_ms(realtime,60);
    atomic_store_explicit(&s->ready,true,memory_order_release);
    s->timed=s->writer?pthread_rwlock_timedrdlock(&s->lock,&deadline):
                       pthread_rwlock_timedwrlock(&s->lock,&deadline);
    if(clock_gettime(CLOCK_MONOTONIC,&end))s->clock_error=errno;
    else s->elapsed=delta_ms(start,end);
    if(!s->timed)s->timed_unlock=pthread_rwlock_unlock(&s->lock);
    return NULL;
}

static int check_case(unsigned index,bool writer)
{
    struct case_state *s=&states[index];
    const char *label=writer?"writer_held":"reader_held";
    s->writer=writer;
    atomic_init(&s->ready,false);
    const int init=pthread_rwlock_init(&s->lock,NULL);
    if(init){report("RWLOCK %s init=%d valid=0\n",label,init);return 0;}
    const int held=writer?pthread_rwlock_wrlock(&s->lock):pthread_rwlock_rdlock(&s->lock);
    if(held){report("RWLOCK %s held=%d valid=0\n",label,held);pthread_rwlock_destroy(&s->lock);return 0;}
    pthread_t thread;
    const int create=pthread_create(&thread,NULL,contender,s);
    if(create) {
        const int unlocked=pthread_rwlock_unlock(&s->lock),destroy=pthread_rwlock_destroy(&s->lock);
        report("RWLOCK %s create=%d unlock=%d destroy=%d valid=0\n",label,create,unlocked,destroy);
        return 0;
    }
    int guard=0;
    for(unsigned i=0;i<200&&!atomic_load_explicit(&s->ready,memory_order_acquire);++i)
        if((guard=wait_ms(5)))break;
    const bool ready=atomic_load_explicit(&s->ready,memory_order_acquire);
    if(ready&&!guard)guard=wait_ms(350);
    const int unlocked=pthread_rwlock_unlock(&s->lock);
    if(unlocked){report("RWLOCK %s guard_unlock=%d valid=0\n",label,unlocked);return 0;}
    const int join=pthread_join(thread,NULL);
    if(join){report("RWLOCK %s join=%d valid=0\n",label,join);return 0;}
    const int destroy=pthread_rwlock_destroy(&s->lock);
    const bool valid=ready&&!guard&&!destroy&&!s->clock_error&&!s->first_unlock&&!s->second_unlock&&
        !s->timed_unlock&&s->first==(writer?EBUSY:0)&&s->second==EBUSY&&s->timed==ETIMEDOUT&&
        s->elapsed>=40&&s->elapsed<=3000;
    report("RWLOCK %s tryread=%d trywrite=%d timed=%d ms=%lld ready=%d guard=%d destroy=%d valid=%d\n",
           label,s->first,s->second,s->timed,(long long)s->elapsed,ready,guard,destroy,valid);
    if(!valid)report("RWLOCK %s clock=%d read_unlock=%d write_unlock=%d timed_unlock=%d\n",
                     label,s->clock_error,s->first_unlock,s->second_unlock,s->timed_unlock);
    return valid;
}

static int check_free(void)
{
    pthread_rwlock_t lock;
    const int init=pthread_rwlock_init(&lock,NULL);
    if(init){report("RWLOCK free init=%d valid=0\n",init);return 0;}
    struct timespec past;
    if(clock_gettime(CLOCK_REALTIME,&past)) {
        report("RWLOCK free clock=%d valid=0\n",errno);
        pthread_rwlock_destroy(&lock);
        return 0;
    }
    --past.tv_sec;
    const int reader=pthread_rwlock_timedrdlock(&lock,&past);
    const int read_unlock=reader?0:pthread_rwlock_unlock(&lock);
    int writer=-1,write_unlock=-1;
    if(!read_unlock) {
        writer=pthread_rwlock_timedwrlock(&lock,&past);
        write_unlock=writer?0:pthread_rwlock_unlock(&lock);
    }
    const int destroy=pthread_rwlock_destroy(&lock);
    const bool valid=!reader&&!read_unlock&&!writer&&!write_unlock&&!destroy;
    report("RWLOCK free expired_read=%d expired_write=%d read_unlock=%d write_unlock=%d destroy=%d valid=%d\n",
           reader,writer,read_unlock,write_unlock,destroy,valid);
    return valid;
}

int main(void)
{
    report("RWLOCK BEGIN build=%s expected_busy=%d expected_timeout=%d\n",BUILD_ID,EBUSY,ETIMEDOUT);
    int valid=check_case(0,false);
    valid&=check_case(1,true);
    valid&=check_free();
    report("RWLOCK END valid=%d\n",valid);
    return valid?0:1;
}
