// SPDX-License-Identifier: MIT
#include <errno.h>
#include <initializer_list>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef __ORBIS__
static_assert(sizeof(struct stat) == 120);
static_assert(__builtin_offsetof(struct stat, st_size) == 72);
static_assert(__builtin_offsetof(struct stat, st_blocks) == 80);
extern "C" int sceKernelDebugOutText(int, const char*);
#define DIR "/data/ps4-kit"
#else
#define DIR "."
#endif

static FILE* report;
static bool recorded = true;
template<class... Args> static void logline(const char* fmt, Args... args)
{
    char line[512];
    int n = snprintf(line, sizeof(line), fmt, args...);
    if (n < 0 || n >= (int)sizeof(line)) {
        recorded = false;
        return;
    }
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stdout);
#endif
    if (!report || fputs(line, report) < 0 || fflush(report) != 0)
        recorded = false;
}

struct Sample {
    struct stat value;
    unsigned char guard[128];
};
static bool intact(const Sample& s)
{
    for (auto v : s.guard)
        if (v != 0xa5) return false;
    return true;
}
static bool checkFile()
{
    const char* path = DIR "/runtime-check.tmp";
    const time_t before = time(nullptr);
    int fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0) {
        logline("open failed errno=%d\n", errno);
        return false;
    }
    static const char data[4096] = {1};
    ssize_t written = write(fd, data, sizeof(data));
    off_t end = lseek(fd, 0, SEEK_END);
    Sample a{}, b{};
    for (auto& v : a.guard) v = 0xa5;
    for (auto& v : b.guard) v = 0xa5;
    int first = fstat(fd, &a.value);
    int second = stat(path, &b.value);
    const time_t after = time(nullptr);
    int closed = close(fd);
    int removed = unlink(path);
    logline("write=%lld end=%lld fstat=%d stat=%d close=%d unlink=%d\n",
            (long long)written, (long long)end, first, second, closed, removed);
    const auto& x = a.value;
    const auto& y = b.value;
    for (const Sample* s : {&a, &b}) {
        const auto& z = s->value;
        logline("%s size=%lld blocks=%lld mode=%o mtime=%lld ctime=%lld atime=%lld guard=%d\n",
                s == &a ? "fstat" : "stat", (long long)z.st_size, (long long)z.st_blocks,
                (unsigned)z.st_mode, (long long)z.st_mtime, (long long)z.st_ctime,
                (long long)z.st_atime, intact(*s));
    }
    logline("clock before=%lld after=%lld\n", (long long)before, (long long)after);
    logline("fstat dev=%llu ino=%llu stat dev=%llu ino=%llu\n",
            (unsigned long long)x.st_dev, (unsigned long long)x.st_ino,
            (unsigned long long)y.st_dev, (unsigned long long)y.st_ino);
    bool ok = true;
    auto check = [&](const char* name, bool pass) {
        logline("#33 %s %s\n", name, pass ? "PASS" : "FAIL");
        ok &= pass;
    };
    check("io", written == 4096 && end == 4096 && !first && !second && !closed && !removed);
    check("guards", intact(a) && intact(b));
    check("size", x.st_size == end && y.st_size == end && end == 4096);
    check("blocks", x.st_blocks == y.st_blocks && x.st_blocks > 0);
    check("mode", x.st_mode == y.st_mode && S_ISREG(x.st_mode) && (x.st_mode & 0600) == 0600);
    check("inode", x.st_ino == y.st_ino);
    check("device", x.st_dev == y.st_dev);
    check("mtime", x.st_mtime == y.st_mtime);
    check("ctime", x.st_ctime == y.st_ctime);
    check("atime", x.st_atime == y.st_atime);
    check("clock", before > 0 && after >= before);
    check("mtime_window", x.st_mtime >= before - 2 && x.st_mtime <= after + 2);
    check("ctime_window", x.st_ctime >= before - 2 && x.st_ctime <= after + 2);
    return ok;
}

static volatile int destroyed;
struct Guard { ~Guard() { ++destroyed; } };
__attribute__((noinline)) static void raiseException() { throw 24; }
__attribute__((noinline)) static void nested() { Guard guard; raiseException(); }

int main()
{
#ifdef __ORBIS__
    mkdir(DIR, 0777);
#endif
    report = fopen(DIR "/runtime-check.log", "a");
    logline("BEGIN build=%s time=%lld\n", BUILD_ID, (long long)time(nullptr));
    bool files = checkFile();
    logline("#33 %s\n", files ? "PASS" : "FAIL");
    logline("%s", "#24 BEFORE_THROW\n");
    int caught = 0;
    try { nested(); }
    catch (int value) { caught = value; }
    catch (...) { caught = -1; }
    bool unwind = caught == 24 && destroyed == 1;
    logline("#24 %s caught=%d destroyed=%d\n", unwind ? "PASS" : "FAIL", caught, (int)destroyed);
    logline("END build=%s %s\n", BUILD_ID, files && unwind && recorded ? "PASS" : "FAIL");
    if (report && fclose(report)) recorded = false;
    return files && unwind && recorded ? 0 : 1;
}
