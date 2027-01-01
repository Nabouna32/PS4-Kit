// SPDX-License-Identifier: MIT
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Contrat de sonde uniquement : les valeurs Orbis restent à qualifier.
// Aucun nom sysctl fourni par un utilisateur ; aucune écriture ni parcours de MIB.
static int valid_text(const char *value, size_t size, size_t capacity)
{
    if (!value || size < 2 || size > capacity || value[size - 1] != '\0')
        return 0;
    int visible = 0;
    for (size_t i = 0; i + 1 < size; ++i) {
        const unsigned char c = (unsigned char)value[i];
        if (c < 0x20 || c > 0x7e)
            return 0;
        visible |= c != 0x20;
    }
    return visible;
}

static int valid_positive_int(int value, size_t size)
{
    return size == sizeof(value) && value > 0;
}

static int valid_cpu_ticks(const long *ticks, size_t size)
{
    if (!ticks || size != 5 * sizeof(*ticks))
        return 0;
    int any = 0;
    for (size_t i = 0; i < 5; ++i) {
        if (ticks[i] < 0)
            return 0;
        any |= ticks[i] != 0;
    }
    return any;
}

#ifdef __ORBIS__
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <ps4-kit/volumes.h>
#include <sys/sysctl.h>
#include <orbis/libkernel.h>
#ifndef BUILD_ID
#error BUILD_ID required
#endif

static void report(const char *fmt, ...)
{
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n >= 0 && (size_t)n < sizeof(line))
        sceKernelDebugOutText(0, line);
}

static void text_field(const char *key)
{
    char value[96];
    // Une terminaison inventée par notre initialisation donnerait un faux succès.
    memset(value, 0x7f, sizeof(value));
    size_t size = sizeof(value);
    errno = 0;
    const int rc = sysctlbyname(key, value, &size, NULL, 0);
    const int error = rc ? errno : 0;
    const int valid = !rc && valid_text(value, size, sizeof(value));
    report("SYSTEM %s rc=%d errno=%d bytes=%zu valid=%d value=%s\n",
           key, rc, error, size, valid, valid ? value : "unavailable");
}

static void int_field(const char *key)
{
    int value = 0;
    size_t size = sizeof(value);
    errno = 0;
    const int rc = sysctlbyname(key, &value, &size, NULL, 0);
    const int error = rc ? errno : 0;
    const int valid = !rc && valid_positive_int(value, size);
    if (valid)
        report("SYSTEM %s rc=%d errno=%d bytes=%zu valid=1 raw=%d\n", key, rc, error, size, value);
    else
        report("SYSTEM %s rc=%d errno=%d bytes=%zu valid=0\n", key, rc, error, size);
}

static void cpu_ticks(void)
{
    long ticks[5] = {-1, -1, -1, -1, -1};
    size_t size = sizeof(ticks);
    errno = 0;
    const int rc = sysctlbyname("kern.cp_time", ticks, &size, NULL, 0);
    const int error = rc ? errno : 0;
    const int valid = !rc && valid_cpu_ticks(ticks, size);
    // Un instantané brut, aucun % calculé. La sémantique/unité reste à confirmer.
    if (valid)
        report("SYSTEM kern.cp_time rc=%d errno=%d bytes=%zu valid=1 raw=%ld,%ld,%ld,%ld,%ld\n",
               rc, error, size, ticks[0], ticks[1], ticks[2], ticks[3], ticks[4]);
    else
        report("SYSTEM kern.cp_time rc=%d errno=%d bytes=%zu valid=0\n", rc, error, size);
}

static void uname_field(void)
{
    struct utsname value;
    memset(&value, 0x7f, sizeof(value));
    errno=0;
    const int rc=uname(&value);
    const int error=rc?errno:0;
    const size_t name=strnlen(value.sysname,sizeof(value.sysname));
    const size_t release=strnlen(value.release,sizeof(value.release));
    const int valid_name=!rc && name<sizeof(value.sysname) && valid_text(value.sysname,name+1,sizeof(value.sysname));
    const int valid_release=!rc && release<sizeof(value.release) && valid_text(value.release,release+1,sizeof(value.release));
    report("SYSTEM uname rc=%d errno=%d namevalid=%d name=%s releasevalid=%d release=%s\n",
           rc,error,valid_name,valid_name?value.sysname:"unavailable",
           valid_release,valid_release?value.release:"unavailable");
}

static void own_file_metadata(void)
{
    const char *path="/app0/eboot.bin";
    struct stat s={0},l={0},f={0};
    s.st_size=l.st_size=f.st_size=-1;
    errno=0;const int a=stat(path,&s),ae=a?errno:0;
    errno=0;const int b=lstat(path,&l),be=b?errno:0;
    errno=0;const int fd=open(path,O_RDONLY|O_NOFOLLOW),oe=fd<0?errno:0;
    errno=0;const int c=fd>=0?fstat(fd,&f):-1,ce=fd<0?oe:c?errno:0;
    const int av=!a&&S_ISREG(s.st_mode)&&s.st_size>0;
    const int bv=!b&&S_ISREG(l.st_mode)&&l.st_size>0;
    const int cv=!c&&S_ISREG(f.st_mode)&&f.st_size>0;
    report("SYSTEM own-file stat rc=%d errno=%d valid=%d lstat rc=%d errno=%d valid=%d\n",a,ae,av,b,be,bv);
    report("SYSTEM own-file open=%d errno=%d fstat rc=%d errno=%d valid=%d size-match=%d\n",
           fd>=0,oe,c,ce,cv,av&&bv&&cv&&s.st_size==l.st_size&&l.st_size==f.st_size);
    if(fd>=0){errno=0;const int close_rc=close(fd);report("SYSTEM own-file close rc=%d errno=%d\n",close_rc,close_rc?errno:0);}
    struct stat absent={0};errno=0;
    const int miss=lstat("/app0/.ps4-kit-requalification-never-created",&absent),me=miss?errno:0;
    report("SYSTEM lstat missing rc=%d errno=%d expected-enoent=%d\n",miss,me,miss!=0&&me==ENOENT);
}

static void volumes(void)
{
    for(unsigned root_index=0;root_index<2;++root_index) {
        const char *path=root_index?"/data":"/app0";
        Ps4KitVolume volume={0};
        const int error=ps4_kit_volume_probe(path,&volume);
        if(!error)report("SYSTEM volume root=%s rc=0 total=%llu available=%llu\n",path,
            (unsigned long long)volume.total_bytes,(unsigned long long)volume.available_bytes);
        else report("SYSTEM volume root=%s error=%d\n",path,error);
    }
    for(unsigned i=0;i<8;++i) {
        char path[24];snprintf(path,sizeof path,"/mnt/usb%u",i);
        const Ps4KitSlot slot=ps4_kit_volume_slot("/mnt",path,ps4_kit_directory_device);
        report("SYSTEM USB slot=%u state=%d error=%d\n",i,slot.state,slot.error);
    }
}

int main(void)
{
    report("SYSTEM BEGIN build=%s\n", BUILD_ID);
    uname_field();
    text_field("kern.ostype");
    text_field("kern.osrelease");
    int_field("hw.ncpu");
    int_field("dev.cpu.0.freq");
    int_field("dev.cpu.0.temperature");
    cpu_ticks();
    own_file_metadata();
    volumes();
    // Ce relevé unique n'est pas un calcul de charge ni un test de température.
    report("SYSTEM END REPORTED_ONLY\n");
    return 0;
}
#else
#include <assert.h>
int main(void)
{
    const char good[] = "Orbis";
    const char embedded[] = {'A', 0, 'B', 0};
    const char control[] = {'A', '\n', 0};
    const char unterminated[] = {'A', 'B'};
    assert(valid_text(good, sizeof(good), sizeof(good)));
    assert(!valid_text(good, 0, sizeof(good)));
    assert(!valid_text(good, 1, sizeof(good)));
    assert(!valid_text(good, sizeof(good)+1, sizeof(good)));
    assert(!valid_text(NULL, sizeof(good), sizeof(good)));
    assert(!valid_text(embedded, sizeof(embedded), sizeof(embedded)));
    assert(!valid_text(control, sizeof(control), sizeof(control)));
    assert(!valid_text(unterminated, sizeof(unterminated), sizeof(unterminated)));
    assert(!valid_text("  ", 3, 3));
    assert(valid_positive_int(8, sizeof(int)));
    assert(!valid_positive_int(0, sizeof(int)));
    assert(!valid_positive_int(-1, sizeof(int)));
    assert(!valid_positive_int(8, sizeof(int)+1));
    assert(!valid_positive_int(8, sizeof(int)-1));
    long ticks[5] = {0, 0, 1, 0, 10};
    assert(valid_cpu_ticks(ticks, sizeof(ticks)));
    assert(!valid_cpu_ticks(ticks, sizeof(ticks)-1));
    assert(!valid_cpu_ticks(ticks, sizeof(ticks)+1));
    assert(!valid_cpu_ticks(NULL, sizeof(ticks)));
    ticks[0] = -1;
    assert(!valid_cpu_ticks(ticks, sizeof(ticks)));
    memset(ticks, 0, sizeof(ticks));
    assert(!valid_cpu_ticks(ticks, sizeof(ticks)));
    puts("SYSTEM host: 20 validation cases PASS");
    return 0;
}
#endif
