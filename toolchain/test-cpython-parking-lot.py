#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exécuter le backend pthread du parking lot CPython exact sur PC.

La structure et les fonctions proviennent des sources CPython patchées ; seuls
les helpers PyTime et le signalement fatal sont remplacés dans ce témoin.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--cc", required=True)
    args = parser.parse_args()
    header = (args.source / "Include/internal/pycore_semaphore.h").read_text()
    inc = '#include "pycore_pythread.h"      // _POSIX_SEMAPHORES'
    assert header.count(inc) == 1
    header = header.replace(inc, '#include <unistd.h>')
    source = (args.source / "Python/parking_lot.c").read_text()
    start = source.index("void\n_PySemaphore_Init(")
    end = source.index("int\n_PySemaphore_Wait(", start)
    wake = source.index("void\n_PySemaphore_Wakeup(", end)
    wake_end = source.index("static void\nenqueue(", wake)
    test = """
#define _POSIX_C_SOURCE 200809L
#define Py_BUILD_CORE 1
#define HAVE_PTHREAD_H 1
#define HAVE_SEM_TIMEDWAIT 1
#define HAVE_BROKEN_POSIX_SEMAPHORES 1
#define PyAPI_FUNC(T) T
#include <errno.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdarg.h>
#include <pthread.h>
typedef int64_t PyTime_t;
enum { Py_PARK_OK, Py_PARK_TIMEOUT, Py_PARK_INTR };
static void Py_FatalError(const char *msg) { fprintf(stderr, "%s\\n", msg); exit(78); }
static _Noreturn void _Py_FatalErrorFormat(const char *fn, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); fprintf(stderr, "%s: ", fn); vfprintf(stderr, fmt, ap);
    va_end(ap); fputc('\\n', stderr); exit(79);
}
static int PyTime_TimeRaw(PyTime_t *now) { struct timespec ts;
    int rc=clock_gettime(CLOCK_REALTIME,&ts); assert(rc==0); *now=ts.tv_sec*INT64_C(1000000000)+ts.tv_nsec; return rc; }
static PyTime_t _PyTime_Add(PyTime_t a, PyTime_t b) { return a+b; }
static void _PyTime_AsTimespec_clamp(PyTime_t v,struct timespec*ts) { ts->tv_sec=v/1000000000; ts->tv_nsec=v%1000000000; }
static int injected;
static int check_timedwait(pthread_cond_t *cond,pthread_mutex_t *mutex,const struct timespec *ts) {
    if(injected) return EINVAL;
    return pthread_cond_timedwait(cond,mutex,ts);
}
#define pthread_cond_timedwait check_timedwait
""" + header + "\n#ifdef _Py_USE_SEMAPHORES\n#error backend POSIX casse encore actif\n#endif\n" + source[start:end] + source[wake:wake_end] + """
static void *wake_later(void *arg) { struct timespec t={0,10000000}; nanosleep(&t,NULL); _PySemaphore_Wakeup(arg); return NULL; }
int main(int argc,char **argv) {
    (void)argv; _PySemaphore sem; _PySemaphore_Init(&sem);
    if(argc>1) { injected=1; (void)_PySemaphore_PlatformWait(&sem,20000000); return 42; }
    for(int i=0;i<30;i++) { _PySemaphore_Wakeup(&sem); assert(_PySemaphore_PlatformWait(&sem,0)==Py_PARK_OK); }
    assert(_PySemaphore_PlatformWait(&sem,20000000)==Py_PARK_TIMEOUT);
    for(int i=0;i<10;i++) { pthread_t t; assert(pthread_create(&t,NULL,wake_later,&sem)==0);
        assert(_PySemaphore_PlatformWait(&sem,i%2?-1:1000000000)==Py_PARK_OK); assert(pthread_join(t,NULL)==0); }
    _PySemaphore_Destroy(&sem);
    puts("PASS semaphore pthread : signal avant attente, timeout, attente finie/infinie, destruction"); return 0;
}
"""
    with tempfile.TemporaryDirectory(prefix="ps4kit-parking-lot-") as temp:
        src = Path(temp) / "test.c"
        exe = Path(temp) / "test"
        src.write_text(test)
        subprocess.run([args.cc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-pthread", str(src), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True, timeout=10)
        failure = subprocess.run([str(exe), "einval"], capture_output=True, text=True, timeout=10)
        if failure.returncode != 79 or "unexpected error from condition variable: 22" not in failure.stderr:
            raise RuntimeError(f"Erreur EINVAL masquée : {failure.returncode} {failure.stderr}")
        print("PASS EINVAL inattendu reste fatal, pas un timeout")


if __name__ == "__main__":
    main()
