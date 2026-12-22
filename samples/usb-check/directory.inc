// SPDX-License-Identifier: MIT
#include <strings.h>

typedef struct {
    int32_t (*open_dir)(uint32_t, int32_t *, uint64_t *);
    int32_t (*read_dir)(int32_t, void *, uint64_t, uint64_t *);
    int32_t (*close_dir)(int32_t);
} DirectoryOps;

typedef struct {
    char video_name[256], child[128];
    int complete;
    unsigned dirs, files, packages, videos, other;
} Summary;

static int safe_child(const char *name)
{
    size_t n = strlen(name);
    if (!n || n >= 127 || *name == '.' || *name == '$' || *name == ' ' ||
        name[n - 1] == ' ' || strstr(name, "..") || strpbrk(name, "/\\:") ||
        !strcasecmp(name, "System Volume Information")) return 0;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)name[i] < 32 || name[i] == 127) return 0;
    return 1;
}

static int parse_entries(const unsigned char *p, size_t left, Summary *out)
{
    static const char *video[] = {".mkv", ".mp4", ".avi", ".mov", ".m4v", ".webm",
                                  ".mpg", ".mpeg", ".ts", ".m2ts", ".wmv", ".vob"};
    Summary next = *out;
    while (left) {
        if (left < 9) return 0;
        size_t length = p[4] | ((size_t)p[5] << 8);
        size_t n = p[7];
        if (!n || length < 9 + n || length > left || p[8 + n] || memchr(p + 8, 0, n))
            return 0;
        const char *name = (const char *)p + 8;
        if (strcmp(name, ".") && strcmp(name, "..")) {
            if (p[6] == 4) {
                ++next.dirs;
                if (!next.child[0] && safe_child(name))
                    memcpy(next.child, name, n + 1);
            }
            else if (p[6] == 8) {
                ++next.files;
                const char *ext = strrchr(name, '.');
                if (ext && !strcasecmp(ext, ".pkg")) ++next.packages;
                for (size_t j = 0; ext && j < sizeof video / sizeof *video; ++j)
                    if (!strcasecmp(ext, video[j])) {
                        ++next.videos;
                        memcpy(next.video_name, name, n + 1);
                    }
            } else ++next.other;
        }
        p += length;
        left -= length;
    }
    *out = next;
    return 1;
}

#ifdef __ORBIS__
#include "file-test.inc"
#endif

static int inspect_root(FILE *log, const DirectoryOps *ops, uint32_t id, int index, Summary *summary)
{
    if (!ops || !ops->open_dir || !ops->read_dir || !ops->close_dir)
        return record(log, "USB291 skip=missing-getdents\n");
    char line[240];
    snprintf(line, sizeof line, "USB291 stage=dir-open index=%d\n", index);
    if (!record(log, line)) return 0;
    int32_t fd = -1;
    uint64_t size = 0;
    int32_t rc = ops->open_dir(id, &fd, &size);
    snprintf(line, sizeof line, "USB291 index=%d dirOpen=%08x size=%llu handle=%d\n",
             index, (unsigned)rc, (unsigned long long)size, fd >= 0);
    int ok = record(log, line);
    if (rc || fd < 0) return ok;
    enum { LIMIT = 65536, PAGES = 16 };
    static _Alignas(64) unsigned char page[LIMIT + 1];
    Summary totals = {0};
    const char *status = "size";
    unsigned pages = 0;
    int intact = 1;
    if (ok && size >= 9 && size <= LIMIT) {
        status = "limit";
        for (; pages < PAGES; ++pages) {
            memset(page, 0, (size_t)size);
            page[size] = 0xa5;
            uint64_t bytes = UINT64_MAX;
            rc = ops->read_dir(fd, page, size, &bytes);
            intact = page[size] == 0xa5;
            if (!intact) { status = "guard"; break; }
            if (rc) { status = "read"; break; }
            if (bytes > size) { status = "length"; break; }
            if (!bytes) { status = "end"; break; }
            if (!parse_entries(page, (size_t)bytes, &totals)) { status = "format"; break; }
        }
        volatile unsigned char *wipe = page;
        for (size_t i = 0; i < sizeof page; ++i) wipe[i] = 0;
    }
    int32_t closed = ops->close_dir(fd);
    snprintf(line, sizeof line,
             "USB291 index=%d result=%s read=%08x close=%08x pages=%u dirs=%u files=%u pkg=%u video=%u other=%u\n",
             index, status, (unsigned)rc, (unsigned)closed, pages, totals.dirs, totals.files,
             totals.packages, totals.videos, totals.other);
    if (!record(log, line) || !ok || !intact || closed) return 0;
    if (summary && !strcmp(status, "end")) {
        totals.complete = 1;
        *summary = totals;
    }
    return 1;
}
