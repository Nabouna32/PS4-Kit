// SPDX-License-Identifier: MIT
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/select.h>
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
#ifdef __ORBIS__
    addr.sin_len = sizeof(addr);
#endif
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
// Échange strictement sur loopback, aucune émission sur le LAN.
static int udp_loopback(void)
{
    int receiver=-1,sender=-1,ok=0;
    struct sockaddr_in local={0};
#ifdef __ORBIS__
    local.sin_len=sizeof(local);
#endif
    local.sin_family=AF_INET;
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    errno=0;
    receiver=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(receiver<0){report("UDP loopback receiver errno=%d\n",errno);goto done;}
    errno=0;
    if(bind(receiver,(struct sockaddr *)&local,sizeof(local))!=0){report("UDP loopback bind errno=%d\n",errno);goto done;}
    socklen_t len=sizeof(local);
    errno=0;
    if(getsockname(receiver,(struct sockaddr *)&local,&len)!=0 || !local.sin_port || receiver>=FD_SETSIZE) {
        report("UDP loopback endpoint errno=%d valid=0\n",errno);goto done;
    }
    sender=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(sender<0){report("UDP loopback sender errno=%d\n",errno);goto done;}
    const char payload[]="KIT-UDP";
    errno=0;
    const ssize_t sent=sendto(sender,payload,sizeof(payload),MSG_DONTWAIT,(struct sockaddr *)&local,sizeof(local));
    if(sent!=(ssize_t)sizeof(payload)){report("UDP loopback send bytes=%zd errno=%d\n",sent,sent<0?errno:0);goto done;}
    fd_set readers;
    FD_ZERO(&readers);FD_SET(receiver,&readers);
    struct timeval deadline={1,0};
    errno=0;
    const int ready=select(receiver+1,&readers,NULL,NULL,&deadline);
    if(ready!=1){report("UDP loopback select rc=%d errno=%d\n",ready,ready<0?errno:0);goto done;}
    char received[32]={0};
    errno=0;
    const ssize_t n=recvfrom(receiver,received,sizeof(received),MSG_DONTWAIT,NULL,NULL);
    ok=n==(ssize_t)sizeof(payload)&&memcmp(received,payload,sizeof(payload))==0;
    report("UDP loopback received=%zd errno=%d exact=%d\n",n,n<0?errno:0,ok);
done:
    if(sender>=0){errno=0;int rc=close(sender);report("UDP loopback sender-close rc=%d errno=%d\n",rc,rc?errno:0);}
    if(receiver>=0){errno=0;int rc=close(receiver);report("UDP loopback receiver-close rc=%d errno=%d\n",rc,rc?errno:0);}
    report("UDP loopback END valid=%d\n",ok);
    return ok;
}

// Répertoire neuf propre à cette sonde ; rien n'est écrit hors de celui-ci.
static int file_fixture(void)
{
#ifdef __ORBIS__
    char dir[]="/data/ps4-kit-stat-XXXXXX";
#else
    char dir[]="/tmp/ps4-kit-stat-XXXXXX";
#endif
    if(!mkdtemp(dir)){report("FILE fixture create errno=%d\n",errno);return 0;}
    char file[128],link[128];
    snprintf(file,sizeof(file),"%s/file",dir);
    snprintf(link,sizeof(link),"%s/link",dir);
    int made_file=0,made_link=0,ok=0;
    errno=0;
    int fd=open(file,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0){report("FILE fixture open errno=%d\n",errno);goto cleanup;}
    made_file=1;
    const char payload[]="KIT-STAT";
    errno=0;
    const ssize_t written=write(fd,payload,sizeof(payload));
    const int we=written<0?errno:0;
    struct stat f={0},s={0},l={0};
    errno=0;int fr=fstat(fd,&f),fe=fr?errno:0;
    errno=0;const int closed=close(fd),cle=closed?errno:0;
    fd=-1;
    errno=0;int sr=stat(file,&s),se=sr?errno:0;
    errno=0;int lr=lstat(file,&l),le=lr?errno:0;
    int valid=written==(ssize_t)sizeof(payload)&&!fr&&!sr&&!lr&&!closed&&
        S_ISREG(f.st_mode)&&S_ISREG(s.st_mode)&&S_ISREG(l.st_mode)&&
        f.st_size==(off_t)sizeof(payload)&&s.st_size==f.st_size&&l.st_size==f.st_size;
    report("FILE regular write=%zd errno=%d fstat=%d/%d stat=%d/%d lstat=%d/%d size-match=%d close=%d/%d\n",
           written,we,fr,fe,sr,se,lr,le,valid,closed,cle);
    errno=0;const int sy=symlink("file",link),sye=sy?errno:0;
    report("FILE symlink rc=%d errno=%d\n",sy,sye);
    if(sy)goto cleanup;
    made_link=1;
    memset(&s,0,sizeof(s));memset(&l,0,sizeof(l));
    errno=0;sr=stat(link,&s);se=sr?errno:0;
    errno=0;lr=lstat(link,&l);le=lr?errno:0;
    char target[16]={0};errno=0;
    const ssize_t n=readlink(link,target,sizeof(target));const int re=n<0?errno:0;
    const int target_ok=n==4&&memcmp(target,"file",4)==0;
    errno=0;int reject=open(link,O_RDONLY|O_NOFOLLOW);const int oe=reject<0?errno:0;
    if(reject>=0)close(reject);
    ok=valid&&!sr&&S_ISREG(s.st_mode)&&!lr&&S_ISLNK(l.st_mode)&&target_ok&&reject<0;
    report("FILE link stat=%d/%d regular=%d lstat=%d/%d symlink=%d readlink=%zd/%d exact=%d nofollow-rejected=%d errno=%d\n",
           sr,se,!sr&&S_ISREG(s.st_mode),lr,le,!lr&&S_ISLNK(l.st_mode),n,re,target_ok,reject<0,oe);
cleanup:
    if(made_link){errno=0;const int rc=unlink(link);if(rc)ok=0;report("FILE cleanup link rc=%d errno=%d\n",rc,rc?errno:0);}
    if(made_file){errno=0;const int rc=unlink(file);if(rc)ok=0;report("FILE cleanup file rc=%d errno=%d\n",rc,rc?errno:0);}
    errno=0;const int rc=rmdir(dir);if(rc)ok=0;report("FILE cleanup directory rc=%d errno=%d\n",rc,rc?errno:0);
    report("FILE fixture END valid=%d\n",ok);
    return ok;
}

static void multicast_options(struct in_addr address)
{
    int fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(fd<0){report("UDP multicast socket errno=%d\n",errno);return;}
    errno=0;int iface=setsockopt(fd,IPPROTO_IP,IP_MULTICAST_IF,&address,sizeof(address)),ie=iface?errno:0;
    unsigned char ttl=1;errno=0;
    int tr=setsockopt(fd,IPPROTO_IP,IP_MULTICAST_TTL,&ttl,sizeof(ttl)),te=tr?errno:0;
    report("UDP multicast options interface=%d/%d ttl=%d/%d no-transmission\n",iface,ie,tr,te);
    close(fd);
}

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
static int good_ipv4(int field, struct in_addr *output)
{
    OrbisNetCtlInfo info = {0};
    int rc = sceNetCtlGetInfo(field, &info);
    char text[17] = {0};
    memcpy(text, info.ip_address, 16);
    struct in_addr address = {0};
    int valid = !rc && inet_pton(AF_INET, text, &address) == 1 && address.s_addr != 0;
    report("INFO NetCtl field=%d rc=%d valid=%d\n", field, rc, valid);
    if(valid&&output)*output=address;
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
    struct in_addr active={0};
    const int active_valid=good_ipv4(ORBIS_NET_CTL_INFO_IP_ADDRESS,&active);
    good_ipv4(ORBIS_NET_CTL_INFO_NETMASK,NULL);
    OrbisNetCtlInfo info = {0};
    rc = sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_ETHER_ADDR, &info);
    unsigned nonzero = 0;
    for (unsigned i=0; i<sizeof(info.ether_addr); ++i)
        nonzero |= (unsigned char)info.ether_addr[i];
    report("INFO NetCtl MAC rc=%d valid=%d\n", rc, !rc && nonzero != 0);
    interfaces();
    bind_check(0, 0);
    bind_check(1900, 1);
    bind_check(5353, 1);
    bind_check(55353, 0);
    udp_loopback();
    if(active_valid)multicast_options(active);
    if (ctl == 0) sceNetCtlTerm();
    if (net_init == 0) sceNetTerm();
}
#endif

int main(void)
{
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
    file_fixture();
#else
    interfaces();
    bind_check(0, 0);
    storage(".");
    const int udp_ok=udp_loopback();
    struct in_addr loop={.s_addr=htonl(INADDR_LOOPBACK)};
    multicast_options(loop);
    const int file_ok=file_fixture();
#endif
    report("PLATFORM END REPORTED_ONLY\n");
#ifdef __ORBIS__
    return 0;
#else
    return !(udp_ok&&file_ok);
#endif
}
