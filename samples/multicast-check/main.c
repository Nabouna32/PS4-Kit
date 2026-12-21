// SPDX-License-Identifier: MIT
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#ifdef __ORBIS__
extern int sceKernelDebugOutText(int, const char *);
#endif

static int report(const char *stage, int result)
{
    const int error = result < 0 ? errno : 0;
    char line[128];
    snprintf(line, sizeof(line), "multicast-check %s result=%d errno=%d\n",
             stage, result, error);
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stderr);
#endif
    return result;
}

int main(void)
{
    int fd = report("socket", socket(AF_INET, SOCK_DGRAM, 0));
    if (fd < 0)
        return 1;

    struct ip_mreq group = {0};
    group.imr_multiaddr.s_addr = htonl(0xefff002aU); // 239.255.0.42
    group.imr_interface.s_addr = htonl(INADDR_ANY);
    int status = report("join", setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                                           &group, sizeof(group)));
    if (status == 0)
        status = report("leave", setsockopt(fd, IPPROTO_IP, IP_DROP_MEMBERSHIP,
                                            &group, sizeof(group)));

    int closed = report("close", close(fd));
    return status != 0 || closed != 0;
}
