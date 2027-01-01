// SPDX-License-Identifier: MIT
#define PS4_KIT_CLOCK_SLEEP_TEST
#include "native-clock-sleep.c"
#include <assert.h>
#include <stdio.h>

static struct timespec fake_now, last;
static int reads, sleeps, interrupted, jump, early, clock_error;
static void reset(time_t sec,long nsec)
{
    fake_now=(struct timespec){sec,nsec};
    last=(struct timespec){0,0};
    reads=sleeps=interrupted=jump=early=clock_error=0;
}
static int read_clock(clockid_t id,struct timespec *out)
{
    assert(id==CLOCK_MONOTONIC || id==CLOCK_REALTIME);
    ++reads;
    if (clock_error) {errno=EIO;return -1;}
    *out=fake_now;return 0;
}
static int sleep_relative(const struct timespec *req,struct timespec *rem)
{
    ++sleeps;last=*req;
    if (interrupted) {
        if(rem) *rem=(struct timespec){0,123};
        errno=EINTR;return -1;
    }
    fake_now.tv_sec+=req->tv_sec;
    fake_now.tv_nsec+=early && sleeps==1 ? req->tv_nsec/2 : req->tv_nsec;
    if(fake_now.tv_nsec>=1000000000L) {++fake_now.tv_sec;fake_now.tv_nsec-=1000000000L;}
    if(jump) fake_now.tv_sec+=10;
    return 0;
}
#define S(id,flags,req,rem) clock_sleep(id,flags,req,rem,read_clock,sleep_relative)
int main(void)
{
    struct timespec request={1000001,100000000},rem={99,99};
    reset(1000000,900000000);
    errno=EBUSY;
    assert(S(CLOCK_MONOTONIC,TIMER_ABSTIME,&request,&rem)==0);
    assert(sleeps==1 && last.tv_sec==0 && last.tv_nsec==200000000 && reads==2);
    assert(rem.tv_sec==99 && rem.tv_nsec==99 && errno==EBUSY);
    // The old stub would have slept for 1000001 seconds.
    reset(1000002,0);
    assert(S(CLOCK_MONOTONIC,TIMER_ABSTIME,&request,NULL)==0 && sleeps==0);
    reset(1000000,900000000);interrupted=1;
    assert(S(CLOCK_MONOTONIC,TIMER_ABSTIME,&request,&rem)==EINTR);
    assert(sleeps==1 && rem.tv_sec==99 && rem.tv_nsec==99 && errno==EBUSY);
    reset(1000000,900000000);early=1;
    assert(S(CLOCK_MONOTONIC,TIMER_ABSTIME,&request,NULL)==0 && sleeps==2);
    assert(last.tv_sec==0 && last.tv_nsec==100000000);
    reset(1000000,900000000);jump=1;
    assert(S(CLOCK_REALTIME,TIMER_ABSTIME,&request,NULL)==0 && sleeps==1);
    assert(last.tv_sec==0 && last.tv_nsec==100000000);
    reset(1000000,900000000);clock_error=1;
    assert(S(CLOCK_MONOTONIC,TIMER_ABSTIME,&request,NULL)==EIO && sleeps==0);
    reset(0,0);interrupted=1;
    request=(struct timespec){0,200000000};
    assert(S(CLOCK_MONOTONIC,0,&request,&rem)==EINTR && reads==0 && sleeps==1 && rem.tv_nsec==123);
    reset(0,0);
    assert(S(CLOCK_MONOTONIC,0,&request,NULL)==0 && reads==0 && sleeps==1 && last.tv_nsec==200000000);
    request.tv_nsec=1000000000;
    assert(S(CLOCK_MONOTONIC,0,&request,NULL)==EINVAL);
    request=(struct timespec){-1,0};
    assert(S(CLOCK_MONOTONIC,0,&request,NULL)==EINVAL);
    assert(S(CLOCK_MONOTONIC,0,NULL,NULL)==EFAULT);
    assert(S(CLOCK_MONOTONIC,32,&request,NULL)==EINVAL);
    assert(S(CLOCK_THREAD_CPUTIME_ID,0,&request,NULL)==EINVAL);
    puts("clock_nanosleep: relative/absolute, past, EINTR, realtime jump, validation OK");
    return 0;
}
