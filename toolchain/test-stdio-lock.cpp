// SPDX-License-Identifier: MIT
#include <atomic>
#include <cassert>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <pthread.h>
#include <string_view>
#include <thread>

extern "C" {
int ps4_stdio_depth();
int __wrap_vfprintf(FILE*,const char*,va_list);
int __wrap_vprintf(const char*,va_list);
int __wrap_fprintf(FILE*,const char*,...);
int __wrap_printf(const char*,...);
int __wrap_fputs(const char*,FILE*);
int __wrap_puts(const char*);
int __wrap_fputc(int,FILE*);
int __wrap_putc(int,FILE*);
int __wrap_putchar(int);
size_t __wrap_fwrite(const void*,size_t,size_t,FILE*);
int __wrap_fflush(FILE*);
void __wrap_perror(const char*);
}

namespace {
std::string_view mode;
std::atomic<int> real_calls{},lock_calls{},unlock_calls{},active{};
int attr_init{},attr_type{},mutex_init{},attr_destroy{};
thread_local int recursion_depth{};
int real_output() {
    ++real_calls;
    if (mode=="private") {
        assert(ps4_stdio_depth()==0);
        return 42;
    }
    assert(ps4_stdio_depth()>0);
    if (recursion_depth++==0) assert(++active==1);
    if (mode=="recursive" && recursion_depth==1) {
        assert(ps4_stdio_depth()==1);
        assert(__wrap_putchar('x')==42);
        assert(ps4_stdio_depth()==1);
    }
    if (mode=="concurrent") std::this_thread::yield();
    if (--recursion_depth==0) assert(--active==0);
    errno=ENOSPC;
    return 42;
}
int call_vfprintf(FILE* f,const char* fmt,...) {
    va_list ap;va_start(ap,fmt);int rc=__wrap_vfprintf(f,fmt,ap);va_end(ap);return rc;
}
int call_vprintf(const char* fmt,...) {
    va_list ap;va_start(ap,fmt);int rc=__wrap_vprintf(fmt,ap);va_end(ap);return rc;
}
}

extern "C" {
int ps4_test_pthread_once(pthread_once_t* once,void(*init)()) {
    if (mode=="once") return EAGAIN;
    const int rc=pthread_once(once,init);errno=EINTR;return rc;
}
int ps4_test_pthread_mutexattr_init(pthread_mutexattr_t* a) {
    ++attr_init; if (mode=="attr") return ENOMEM;return pthread_mutexattr_init(a);
}
int ps4_test_pthread_mutexattr_settype(pthread_mutexattr_t* a,int type) {
    ++attr_type;assert(type==PTHREAD_MUTEX_RECURSIVE);
    if (mode=="type") return EINVAL;
    return pthread_mutexattr_settype(a,type);
}
int ps4_test_pthread_mutex_init(pthread_mutex_t* m,const pthread_mutexattr_t* a) {
    ++mutex_init;if (mode=="init") return EAGAIN;return pthread_mutex_init(m,a);
}
int ps4_test_pthread_mutexattr_destroy(pthread_mutexattr_t* a) {
    ++attr_destroy;const int rc=pthread_mutexattr_destroy(a);
    return mode=="destroy" ? EINVAL : rc;
}
int ps4_test_pthread_mutex_lock(pthread_mutex_t* m) {
    ++lock_calls;if (mode=="lock") return EBUSY;
    const int rc=pthread_mutex_lock(m);errno=EINTR;return rc;
}
int ps4_test_pthread_mutex_unlock(pthread_mutex_t* m) {
    ++unlock_calls;const int rc=pthread_mutex_unlock(m);errno=EINTR;
    return mode=="unlock" ? EPERM : rc;
}
int __real_vfprintf(FILE*,const char*,va_list) { return real_output(); }
int __real_vprintf(const char*,va_list) { return real_output(); }
int __real_fputs(const char*,FILE*) {return real_output();}
int __real_puts(const char*) {return real_output();}
int __real_fputc(int,FILE*) {return real_output();}
int __real_putc(int,FILE*) {return real_output();}
int __real_putchar(int) {return real_output();}
size_t __real_fwrite(const void*,size_t,size_t,FILE*) {return (size_t)real_output();}
int __real_fflush(FILE*) {return real_output();}
void __real_perror(const char*) {
    if (mode=="normal") assert(errno==EDOM); // preserve caller errno across lock
    (void)real_output();
}
}

int main(int argc,char** argv)
{
    assert(argc==2);mode=argv[1];
    if (mode=="private") {
        FILE local{}; // shared stdio lock not needed for a private stack FILE
        assert(call_vfprintf(&local,"x")==42 && real_calls==1 && lock_calls==0);
        assert(attr_init==0 && ps4_stdio_depth()==0);return 0;
    }
    if (mode=="normal") {
        assert(call_vfprintf(stdout,"x")==42 && errno==ENOSPC);
        assert(call_vprintf("x")==42 && errno==ENOSPC);
        assert(__wrap_fprintf(stdout,"x")==42 && __wrap_printf("x")==42);
        assert(__wrap_fputs("x",stdout)==42 && __wrap_puts("x")==42);
        assert(__wrap_fputc('x',stdout)==42 && __wrap_putc('x',stdout)==42);
        assert(__wrap_putchar('x')==42 && __wrap_fwrite("x",1,1,stdout)==42);
        assert(__wrap_fflush(stdout)==42);
        errno=EDOM;__wrap_perror("x");assert(errno==ENOSPC);
        assert(real_calls==12 && lock_calls==12 && unlock_calls==12);
        assert(attr_init==1 && attr_type==1 && mutex_init==1 && attr_destroy==1);
    } else if (mode=="recursive") {
        assert(__wrap_fputs("x",stdout)==42 && real_calls==2);
        assert(lock_calls==2 && unlock_calls==2);
    } else if (mode=="concurrent") {
        auto task=[] {for(int i=0;i<100;++i) {
            assert(__wrap_fputs("x",stdout)==42);assert(ps4_stdio_depth()==0);
        }};
        std::thread a(task),b(task);a.join();b.join();
        assert(real_calls==200 && lock_calls==200 && unlock_calls==200 && active==0);
    } else {
        int expected= mode=="once"||mode=="init" ? EAGAIN : mode=="attr" ? ENOMEM :
                      mode=="lock" ? EBUSY : mode=="unlock" ? EPERM : EINVAL;
        const bool released_failure=mode=="unlock";
        assert(__wrap_fputs("x",stdout)==EOF && errno==expected);
        assert(ps4_stdio_depth()==0);
        assert(real_calls==(released_failure?1:0));
        assert(unlock_calls==(released_failure?1:0));
        assert(__wrap_printf("x")==EOF && errno==expected);
        assert(__wrap_fwrite("x",1,1,stdout)==0 && errno==expected);
        __wrap_perror("x");assert(errno==expected);
        assert(real_calls==(released_failure?1:0));
        assert(unlock_calls==(released_failure?1:0));
        if (mode=="lock") assert(lock_calls==4);
        else assert(lock_calls==(released_failure?1:0));
        if (mode=="attr") assert(attr_destroy==0 && mutex_init==0);
        if (mode=="type") assert(attr_destroy==1 && mutex_init==0);
        if (mode=="init") assert(attr_destroy==1 && mutex_init==1);
    }
    assert(ps4_stdio_depth()==0);
    return 0;
}
