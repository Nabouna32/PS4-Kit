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

enum { WORKERS=3, PAYLOAD=0x5a17 };
// The exported type is opaque to this witness; guard its neighboring fields.
static struct {
    uint32_t before;
    pthread_once_t value;
    uint32_t after;
} guarded_once={.before=UINT32_C(0x13572468),.value=PTHREAD_ONCE_INIT,.after=UINT32_C(0x24681357)};
static pthread_key_t key;
static atomic_int arrivals,run,init_calls,payload,init_sleep;

struct slot {
    int index;
    int wait,once_first,once_second,visible,set,clear;
    bool initial_null,own_value,cleared;
    atomic_int destructor_calls;
};

static void report(const char *fmt,...)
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

static int pause_ms(long ms)
{
    struct timespec delay={ms/1000,(ms%1000)*1000000L};
    while(nanosleep(&delay,&delay)!=0)
        if(errno!=EINTR)return errno;
    return 0;
}

static void init_once(void)
{
    atomic_fetch_add_explicit(&init_calls,1,memory_order_relaxed);
    // Leave time for the other callers to reach pthread_once.
    atomic_store_explicit(&init_sleep,pause_ms(15),memory_order_relaxed);
    atomic_store_explicit(&payload,PAYLOAD,memory_order_relaxed);
}

static void destroy_value(void *value)
{
    struct slot *entry=value;
    atomic_fetch_add_explicit(&entry->destructor_calls,1,memory_order_relaxed);
}

static void *worker(void *opaque)
{
    struct slot *entry=opaque;
    atomic_fetch_add(&arrivals,1);
    // No unbounded spin if the coordinator cannot start the test.
    for(unsigned i=0;!atomic_load(&run)&&i<1000;++i)
        if((entry->wait=pause_ms(1))!=0)break;
    if(!entry->wait&&!atomic_load(&run))entry->wait=ETIMEDOUT;
    if(entry->wait)return NULL;
    entry->once_first=pthread_once(&guarded_once.value,init_once);
    entry->visible=atomic_load_explicit(&payload,memory_order_relaxed);
    entry->once_second=pthread_once(&guarded_once.value,init_once);
    entry->initial_null=pthread_getspecific(key)==NULL;
    entry->set=pthread_setspecific(key,entry);
    if(!entry->set) {
        entry->own_value=pthread_getspecific(key)==entry;
        if(entry->index==2) {
            entry->clear=pthread_setspecific(key,NULL);
            entry->cleared=pthread_getspecific(key)==NULL;
        }
    }
    if(entry->index==1)pthread_exit(NULL);
    return NULL;
}

int main(void)
{
    report("PTHREAD_ONCE_KEY BEGIN build=%s workers=%d\n",BUILD_ID,WORKERS);
    struct slot slots[WORKERS+1]={0};
    pthread_t threads[WORKERS];
    for(int i=0;i<=WORKERS;++i) {
        slots[i].index=i;
        atomic_init(&slots[i].destructor_calls,0);
    }
    const int key_rc=pthread_key_create(&key,destroy_value);
    if(key_rc) {
        report("PTHREAD_ONCE_KEY key_create=%d valid=0\n",key_rc);
        return 1;
    }
    const bool main_initial=pthread_getspecific(key)==NULL;
    const int main_set=pthread_setspecific(key,&slots[WORKERS]);
    unsigned created=0;
    int create_rc=0,start_wait=0,join_rc=0;
    if(main_set==0) {
        for(;created<WORKERS;++created) {
            create_rc=pthread_create(&threads[created],NULL,worker,&slots[created]);
            if(create_rc)break;
        }
        for(unsigned i=0;atomic_load(&arrivals)<(int)created&&i<500;++i)
            if((start_wait=pause_ms(1))!=0)break;
        if(!start_wait&&atomic_load(&arrivals)<(int)created)start_wait=ETIMEDOUT;
    }
    atomic_store(&run,1);
    const int first=pthread_once(&guarded_once.value,init_once);
    const int main_payload=atomic_load_explicit(&payload,memory_order_relaxed);
    const int second=pthread_once(&guarded_once.value,init_once);
    // Always release the gate and join every successfully created worker.
    for(unsigned i=0;i<created;++i) {
        const int rc=pthread_join(threads[i],NULL);
        if(rc&&!join_rc)join_rc=rc;
    }
    if(join_rc) {
        // A failed join precludes inspecting non-atomic worker fields or
        // deleting the live key. The process ends with a visible failure.
        report("PTHREAD_ONCE_KEY join=%d valid=0\n",join_rc);
        return 1;
    }
    const bool guard_ok=guarded_once.before==UINT32_C(0x13572468)&&guarded_once.after==UINT32_C(0x24681357);
    bool valid=guard_ok&&main_initial&&main_set==0&&create_rc==0&&created==WORKERS&&
               start_wait==0&&first==0&&second==0&&main_payload==PAYLOAD&&
               atomic_load(&init_calls)==1&&atomic_load(&init_sleep)==0;
    report("ONCE calls=%d payload=%d rc=%d/%d create=%d ready=%d sleep=%d guard=%d valid=%d\n",
           atomic_load(&init_calls),main_payload,first,second,create_rc,start_wait,
           atomic_load(&init_sleep),guard_ok,valid);
    for(unsigned i=0;i<created;++i) {
        const struct slot *entry=&slots[i];
        const int destroys=atomic_load(&entry->destructor_calls);
        const bool ok=!entry->wait&&!entry->once_first&&!entry->once_second&&
            entry->visible==PAYLOAD&&entry->initial_null&&!entry->set&&entry->own_value&&
            (i==2?(!entry->clear&&entry->cleared&&destroys==0):destroys==1);
        report("KEY worker=%u wait=%d once=%d/%d payload=%d initially_null=%d set=%d own=%d clear=%d cleared=%d destroy=%d valid=%d\n",
               i,entry->wait,entry->once_first,entry->once_second,entry->visible,
               entry->initial_null,entry->set,entry->own_value,entry->clear,entry->cleared,destroys,ok);
        valid=valid&&ok;
    }
    const bool main_own=pthread_getspecific(key)==&slots[WORKERS];
    const int delete_rc=pthread_key_delete(key);
    // POSIX deletion does not invoke destructors for existing values.
    const int main_destroy=atomic_load(&slots[WORKERS].destructor_calls);
    valid=valid&&main_own&&delete_rc==0&&main_destroy==0;
    report("KEY main_initial=%d main_set=%d own=%d delete=%d destroy=%d valid=%d\n",
           main_initial,main_set,main_own,delete_rc,main_destroy,valid);
    report("PTHREAD_ONCE_KEY END valid=%d\n",valid);
    return valid?0:1;
}
