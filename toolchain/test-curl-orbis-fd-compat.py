#!/usr/bin/env python3
"""Exécuter les blocs FD exacts du candidat curl sur hôte, sans réseau."""
from pathlib import Path
import argparse
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
def extract(source, start, end):
    return source[source.index(start):source.index(end, source.index(start))]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    args = parser.parse_args()
    source = args.source
    nonblock = extract((source/"lib/curlx/nonblock.c").read_text(),
                       "int curlx_nonblock(", "\n}")
    nonblock += "\n}"
    socket = extract((source/"lib/cf-socket.c").read_text(),
                     "  if(ps4_kit_fd_set_inheritable(*sockfd, 0) < 0)",
                     "\n#if defined(USE_IPV6)")
    pipe = extract((source/"lib/socketpair.c").read_text(), "static int wakeup_pipe(",
                   "\n#elif defined(HAVE_SOCKETPAIR)")
    fixture = r'''#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdatomic.h>
#include <string.h>
#include "ps4-kit/fd.h"
#include "ps4-kit/socket.h"
#define TRUE 1
#define FALSE 0
#define CURL_SOCKET_BAD -1
#define CURLE_COULDNT_CONNECT 7
typedef int curl_socket_t;
static int denied, calls, close_calls, infos, error_flag, close_real, pipe_fail;
int __real_fcntl(int fd, int cmd, ...);
int __wrap_fcntl(int fd, int cmd, ...)
{
  if(close_real && (cmd==F_GETFL || cmd==F_SETFL)) {
    if(pipe_fail) { errno=EACCES; return -1; }
    va_list ap; va_start(ap,cmd); int arg=va_arg(ap,int); va_end(ap);
    return __real_fcntl(fd,cmd,arg);
  }
  if (denied) { errno=denied; return -1; }
  if (cmd==F_GETFD) return FD_CLOEXEC;
  if (cmd==F_GETFL) return O_NONBLOCK;
  assert(0);
}
int __wrap_setsockopt(int fd,int level,int opt,const void *data,socklen_t size)
{
  assert(fd>=0 && level==SOL_SOCKET && opt==PS4_KIT_ORBIS_SOCKET_NONBLOCK_OPTION);
  assert(size==sizeof(int) && (*(const int*)data==0 || *(const int*)data==1));
  ++calls;
  if(error_flag) { errno=EACCES; return -1; }
  return 0;
}
static void sclose(int fd) { if(close_real) assert(close(fd)==0); ++close_calls; }
struct Easy { struct { int fopensocket; } set; struct { int os_errno; } state; };
struct Address { int family; };
#define failf(...) ((void)0)
#define infof(...) (++infos)
'''
    fixture += nonblock + "\n" + pipe + "\n"
    fixture += "static int open_flags(struct Easy *data,struct Address *addr,int *sockfd) {\n" + socket + "\n return 0; }\n"
    fixture += r'''
int main(void)
{
  int fd=8;
  struct Easy e={0};
  struct Address a={AF_INET};
  denied=EINVAL;
  assert(open_flags(&e,&a,&fd)==0 && fd==8 && infos==1 && close_calls==0);
  a.family=AF_INET6;
  assert(open_flags(&e,&a,&fd)==0 && infos==2);
  e.set.fopensocket=1;
  assert(open_flags(&e,&a,&fd)==CURLE_COULDNT_CONNECT && fd==-1 && close_calls==1);
  fd=8; e.set.fopensocket=0; a.family=AF_UNIX;
  assert(open_flags(&e,&a,&fd)==CURLE_COULDNT_CONNECT && close_calls==2);
  fd=8; a.family=AF_INET; denied=EACCES;
  assert(open_flags(&e,&a,&fd)==CURLE_COULDNT_CONNECT && e.state.os_errno==EACCES && close_calls==3);
  assert(curlx_nonblock(9,1)==0 && calls==1);
  error_flag=1; assert(curlx_nonblock(9,1)==-1 && errno==EACCES && calls==2);
  /* Vrai pipe : accepter uniquement EINVAL CLOEXEC et vérifier les deux modes. */
  int ends[2];
  denied=EINVAL; close_real=1;
  int before=close_calls;
  assert(wakeup_pipe(ends,true)==0 && calls==2 && close_calls==before);
  assert(__real_fcntl(ends[0],F_GETFL,0)&O_NONBLOCK);
  assert(__real_fcntl(ends[1],F_GETFL,0)&O_NONBLOCK);
  char byte=0;
  assert(read(ends[0],&byte,1)==-1 && errno==EAGAIN);
  assert(write(ends[1],"x",1)==1 && read(ends[0],&byte,1)==1 && byte=='x');
  assert(close(ends[0])==0 && close(ends[1])==0);
  /* Le mode bloquant n'est pas exonéré ; ni les autres erreurs. */
  assert(wakeup_pipe(ends,false)==-1 && ends[0]==-1 && ends[1]==-1 && errno==EINVAL);
  denied=EACCES;
  assert(wakeup_pipe(ends,true)==-1 && ends[0]==-1 && ends[1]==-1 && errno==EACCES);
  denied=EINVAL; pipe_fail=1;
  assert(wakeup_pipe(ends,true)==-1 && ends[0]==-1 && ends[1]==-1 && errno==EACCES);
  assert(close_calls==before+6 && calls==2);
  puts("curl FD compatibility: exact socket and real pipe cases PASS");
}
'''
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp)
        c = path/"test.c"
        c.write_text(fixture)
        subprocess.run(["clang-23", "-std=c11", "-D__ORBIS__", "-DUSE_IPV6",
                        "-DPS4_KIT_CURL_INET_FD_COMPAT=1", "-fsanitize=undefined",
                        "-Wall", "-Wextra", "-Werror", "-I"+str(ROOT/"runtime"),
                        str(c), "-Wl,--wrap=fcntl,--wrap=setsockopt", "-o", str(path/"test")],check=True)
        subprocess.run([str(path/"test")],check=True)

if __name__ == "__main__":
    main()
