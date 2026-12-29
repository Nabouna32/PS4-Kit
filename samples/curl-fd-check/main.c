// SPDX-License-Identifier: MIT
#ifndef __ORBIS__
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <stdint.h>
#include <curl/curl.h>
#include "ps4-kit/fd.h"

#ifdef __ORBIS__
extern int sceKernelDebugOutText(int, const char *);
extern int32_t sceKernelFcntl(int32_t, int32_t, ...);
static FILE *log_file;
static int log_failed;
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
    const int saved_errno = errno;
    sceKernelDebugOutText(0, line);
    if(log_file && (fputs(line, log_file) < 0 || fflush(log_file))) {
        log_failed = 1;
        sceKernelDebugOutText(0, "#599 LOG_WRITE_FAIL\n");
    }
    errno = saved_errno;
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

#ifdef __ORBIS__
static void check_native(const char *kind, int fd)
{
    report("#599 NATIVE kind=%s\n", kind);
    fd_control(fd, F_GETFD, 0);
    int32_t kernel_get = sceKernelFcntl(fd, F_GETFD, 0);
    report("#599 sceKernelFcntl GETFD=0x%08x\n", (unsigned)kernel_get);
    fd_control(fd, F_SETFD, FD_CLOEXEC);
    fd_control(fd, F_GETFD, 0);
    int32_t kernel_set = sceKernelFcntl(fd, F_SETFD, FD_CLOEXEC);
    int32_t kernel_after = sceKernelFcntl(fd, F_GETFD, 0);
    report("#599 sceKernelFcntl SETFD=0x%08x GETFD_after=0x%08x\n",
           (unsigned)kernel_set, (unsigned)kernel_after);
}
#endif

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
#ifdef __ORBIS__
    if(!atomic) check_native("pipe", fds[0]);
#endif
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
#ifdef __ORBIS__
    // Un journal neuf par identifiant de build : aucun profil, aucun écrasement.
    if(mkdir("/data/ps4-kit", 0700) && errno != EEXIST) {
        report("#599 LOG_MKDIR_FAIL errno=%d\n", errno);
        log_failed = 1;
    } else {
        log_file = fopen("/data/ps4-kit/fd599-" BUILD_ID ".log", "wx");
        if(!log_file) {
            report("#599 LOG_OPEN_FAIL errno=%d\n", errno);
            log_failed = 1;
        }
    }
#endif
    report("#599 BEGIN build=%s curl=%s\n",BUILD_ID,LIBCURL_VERSION);
    if(LIBCURL_VERSION_NUM!=0x081600) return 2;
    int checked=check_pair(0);
    int atomic=check_pair(1);
#ifdef __ORBIS__
    if(log_file) check_native("file", fileno(log_file));
    errno=0;
    int sock=socket(AF_INET, SOCK_STREAM, 0);
    int sock_error=errno;
    report("#599 socket result=%d errno=%d\n",sock>=0,sock_error);
    if(sock>=0) {
        check_native("socket",sock);
        errno=0;
        int closed=close(sock);
        report("#599 socket close=%d errno=%d\n",closed,closed?errno:0);
    }
#endif
    int curl=check_curl();
    report("#599 END checked_pipe=%d pipe2=%d curl=%d\n",checked,atomic,curl);
#ifdef __ORBIS__
    int close_failed = log_file ? fclose(log_file) != 0 : 1;
    log_file = NULL;
    report("#599 LOG_RESULT failed=%d close_failed=%d\n", log_failed, close_failed);
    return checked || atomic || curl || log_failed || close_failed;
#else
    return checked || atomic || curl;
#endif
}
