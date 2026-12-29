// SPDX-License-Identifier: MIT
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>
#ifdef __ORBIS__
#include <orbis/Net.h>
#include <orbis/NetCtl.h>
#include <orbis/Sysmodule.h>
#include <orbis/libkernel.h>
static FILE *journal;
static int journal_failed;
#endif

static void report(const char *fmt, ...)
{
    int saved = errno;
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(line))
        return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
    if (journal && (fputs(line, journal) < 0 || fflush(journal))) {
        journal_failed = 1;
        sceKernelDebugOutText(0, "PLATFORM LOG_WRITE_FAIL\n");
    }
#else
    fputs(line, stdout);
    fflush(stdout);
#endif
    errno = saved;
}

static void bind_check(unsigned port, int reuse)
{
    errno = 0;
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    report("SSDP socket port=%u ok=%d errno=%d\n", port, fd >= 0, fd < 0 ? errno : 0);
    if (fd < 0) return;
    if (reuse) {
        int option = 1;
        int rc = setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));
        report("SSDP reuse port=%u rc=%d errno=%d\n", port, rc, rc ? errno : 0);
        if (rc) goto cleanup;
    }
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    errno = 0;
    int rc = bind(fd, (struct sockaddr *)&addr, sizeof(addr));
    report("SSDP bind port=%u rc=%d errno=%d\n", port, rc, rc ? errno : 0);
    if (!rc) {
        socklen_t len = sizeof(addr);
        rc = getsockname(fd, (struct sockaddr *)&addr, &len);
        report("SSDP assigned port=%u rc=%d nonzero=%d matches=%d errno=%d\n",
            port, rc, !rc && addr.sin_port != 0,
            !rc && (!port || ntohs(addr.sin_port) == port), rc ? errno : 0);
    }
cleanup:
    rc = close(fd);
    report("SSDP close port=%u rc=%d errno=%d\n", port, rc, rc ? errno : 0);
}

// No addresses, interface names, MAC or other identifying values in the log.
static void interfaces(void)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd >= 0) {
        struct ifreq buffer[32] = {0};
        struct ifconf conf = {0};
        conf.ifc_len = sizeof(buffer);
        conf.ifc_buf = (char *)buffer;
        errno = 0;
        int rc = ioctl(fd, SIOCGIFCONF, &conf);
        report("SSDP ifconf rc=%d errno=%d bytes=%d valid=%d\n", rc, rc ? errno : 0,
               rc ? 0 : conf.ifc_len,
               !rc && conf.ifc_len >= 0 && (size_t)conf.ifc_len <= sizeof(buffer));
        close(fd);
    } else {
        report("SSDP ifconf socket failed errno=%d\n", errno);
    }
    struct ifaddrs *list = NULL;
    errno = 0;
    int rc = getifaddrs(&list);
    int err = rc ? errno : 0;
    unsigned count = 0, ipv4 = 0, multicast = 0, broadcast = 0;
    if (!rc) {
        for (const struct ifaddrs *x = list; x && count < 64; x = x->ifa_next) {
            ++count;
            if (!x->ifa_addr || x->ifa_addr->sa_family != AF_INET ||
                !(x->ifa_flags & IFF_UP) || (x->ifa_flags & IFF_LOOPBACK)) continue;
            ++ipv4;
            if (x->ifa_flags & IFF_MULTICAST) ++multicast;
            if (x->ifa_flags & IFF_BROADCAST) ++broadcast;
        }
        freeifaddrs(list);
    }
    report("SSDP getifaddrs rc=%d errno=%d count=%u ipv4=%u multicast=%u broadcast=%u capped=%d\n",
           rc, err, count, ipv4, multicast, broadcast, count == 64);
}

static void storage(const char *path)
{
    struct statvfs s = {0};
    errno = 0;
    int rc = statvfs(path, &s);
    unsigned long long unit = (unsigned long long)s.f_frsize;
    int valid = !rc && unit && s.f_bavail <= s.f_blocks;
    report("INFO statvfs path=%s rc=%d errno=%d valid=%d unit=%llu blocks=%llu available=%llu\n",
           path, rc, rc ? errno : 0, valid, valid ? unit : 0,
           valid ? (unsigned long long)s.f_blocks : 0,
           valid ? (unsigned long long)s.f_bavail : 0);
}

#ifdef __ORBIS__
static int good_ipv4(int field)
{
    OrbisNetCtlInfo info = {0};
    int rc = sceNetCtlGetInfo(field, &info);
    char text[17] = {0};
    memcpy(text, info.ip_address, 16);
    struct in_addr address = {0};
    int valid = !rc && inet_pton(AF_INET, text, &address) == 1 && address.s_addr != 0;
    report("INFO NetCtl field=%d rc=%d valid=%d\n", field, rc, valid);
    return valid;
}

static void platform(void)
{
    OrbisKernelSwVersion sw = {0};
    sw.Size = sizeof(sw);
    int rc = sceKernelGetSystemSwVersion(&sw);
    int valid = !rc && sw.Version != 0;
    report("INFO firmware rc=%d valid=%d version=%08x struct-size=%zu\n",
           rc, valid, valid ? (unsigned)sw.Version : 0U, sizeof(sw));
    const int net_init = sceNetInit();
    int module = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NETCTL);
    int ctl = sceNetCtlInit();
    report("INFO NetCtl init=%d module=%d net=%d\n", ctl, module, net_init);
    good_ipv4(ORBIS_NET_CTL_INFO_IP_ADDRESS);
    good_ipv4(ORBIS_NET_CTL_INFO_NETMASK);
    OrbisNetCtlInfo info = {0};
    rc = sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_ETHER_ADDR, &info);
    unsigned nonzero = 0;
    for (unsigned i=0; i<sizeof(info.ether_addr); ++i)
        nonzero |= (unsigned char)info.ether_addr[i];
    report("INFO NetCtl MAC rc=%d valid=%d\n", rc, !rc && nonzero != 0);
    interfaces();
    bind_check(0, 0);
    bind_check(1900, 1);
    bind_check(55353, 0);
    if (ctl == 0) sceNetCtlTerm();
    if (net_init == 0) sceNetTerm();
}
#endif

int main(void)
{
#ifdef __ORBIS__
    if (mkdir("/data/ps4-kit", 0700) && errno != EEXIST) {
        journal_failed = 1;
        report("PLATFORM LOG_MKDIR_FAIL errno=%d\n", errno);
    } else {
        journal = fopen("/data/ps4-kit/platform609-" BUILD_ID ".log", "wx");
        if (!journal) {
            journal_failed = 1;
            report("PLATFORM LOG_OPEN_FAIL errno=%d\n", errno);
        }
    }
#endif
    report("PLATFORM BEGIN build=%s\n", BUILD_ID);
    struct utsname names = {0};
    int rc = uname(&names);
    report("INFO uname rc=%d errno=%d sysname-available=%d release-available=%d\n",
           rc, rc ? errno : 0, !rc && names.sysname[0], !rc && names.release[0]);
#ifdef __ORBIS__
    platform();
    storage("/data");
    storage("/user");
    storage("/app0");
#else
    interfaces();
    bind_check(0, 0);
    storage(".");
#endif
    report("PLATFORM END\n");
#ifdef __ORBIS__
    int close_failed = journal ? fclose(journal) != 0 : 1;
    journal = NULL;
    report("PLATFORM LOG_RESULT failed=%d close_failed=%d\n", journal_failed, close_failed);
    return journal_failed || close_failed;
#else
    return 0;
#endif
}
