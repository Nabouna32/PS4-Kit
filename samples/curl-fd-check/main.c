// SPDX-License-Identifier: MIT
#ifndef __ORBIS__
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include <curl/curl.h>
#include "ps4-kit/fd.h"

#ifdef __ORBIS__
extern int sceKernelDebugOutText(int, const char *);
#endif

static void report(const char *fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    if(n < 0 || (size_t)n >= sizeof(line)) return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stdout);
    fflush(stdout);
#endif
}

static int fd_control(int fd, int command, int argument)
{
    errno = 0;
    int rc = fcntl(fd, command, argument);
    int error = errno;
    report("#599 fcntl cmd=%d arg=%#x result=%d errno=%d\n", command, argument, rc, error);
    errno = error;
    return rc;
}

static int check_pair(int atomic)
{
    int fds[2] = {-1,-1};
    errno = 0;
    int rc = atomic ? pipe2(fds, O_CLOEXEC | O_NONBLOCK) : pipe(fds);
    int error = errno;
    report("#599 %s result=%d errno=%d\n", atomic ? "pipe2" : "pipe", rc, error);
    if(rc) return 1;
    int bad = 0;
    for(int i=0; i<2; ++i) {
        report("#599 %s end=%d\n", atomic ? "pipe2" : "pipe", i);
        int inheritable = fd_control(fds[i], F_GETFD, 0);
        int flags = fd_control(fds[i], F_GETFL, 0);
        if(atomic) {
            // Le retour de pipe2 ne suffit pas : vérifier les deux bits.
            if(inheritable < 0 || flags < 0 || !(inheritable & FD_CLOEXEC) || !(flags & O_NONBLOCK))
                bad = 1;
        } else {
            int fd_rc = ps4_kit_fd_set_inheritable_with(fds[i], 0, fd_control);
            int fd_error = fd_rc ? errno : 0;
            int nb_rc = ps4_kit_fd_set_nonblocking_with(fds[i], 1, fd_control);
            int nb_error = nb_rc ? errno : 0;
            report("#599 checked FD=%d errno=%d NB=%d errno=%d\n",
                   fd_rc, fd_error, nb_rc, nb_error);
            if(fd_rc || nb_rc) bad = 1;
        }
    }
    // Ne jamais lire ou écrire sur un pipe dont le contrat n'est pas prouvé.
    for(int i=0;i<2;++i) {
        errno=0;
        int closed=close(fds[i]);
        int close_error=closed ? errno : 0;
        report("#599 close end=%d result=%d errno=%d\n",i,closed,close_error);
        if(closed) bad=1;
    }
    return bad;
}

static int check_curl(void)
{
    errno=0;
    CURLcode global=curl_global_init(CURL_GLOBAL_DEFAULT);
    int error=errno;
    report("#599 curl_global_init=%d errno=%d\n",(int)global,error);
    if(global!=CURLE_OK) return 1;
    errno=0;
    CURL *easy=curl_easy_init();
    error=errno;
    report("#599 curl_easy_init=%d errno=%d\n",easy!=NULL,error);
    errno=0;
    CURLM *multi=curl_multi_init();
    error=errno;
    report("#599 curl_multi_init=%d errno=%d\n",multi!=NULL,error);
    int bad=!(easy&&multi);
    if(multi) {
        CURLMcode closed=curl_multi_cleanup(multi);
        report("#599 curl_multi_cleanup=%d\n",(int)closed);
        if(closed!=CURLM_OK) bad=1;
    }
    if(easy) curl_easy_cleanup(easy);
    curl_global_cleanup();
    return bad;
}

int main(void)
{
    report("#599 BEGIN build=%s curl=%s\n",BUILD_ID,LIBCURL_VERSION);
    if(LIBCURL_VERSION_NUM!=0x081600) return 2;
    int checked=check_pair(0);
    int atomic=check_pair(1);
    int curl=check_curl();
    report("#599 END checked_pipe=%d pipe2=%d curl=%d\n",checked,atomic,curl);
    return checked || atomic || curl;
}
