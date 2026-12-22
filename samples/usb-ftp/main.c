// SPDX-License-Identifier: MIT
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#ifdef __ORBIS__
extern int sceNetInit(void);
extern int sceNetTerm(void);
#endif

static FILE *journal;
static struct in_addr server;
static char reply[1024];
static int control = -1;

static void trace(const char *step, int value)
{
    fprintf(journal, "USB308 %s=%d\n", step, value);
    fflush(journal);
}

static int dial(unsigned port)
{
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr = server;
    addr.sin_port = htons(port);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { trace("socket_errno", errno); return -1; }
    struct timeval limit = {5, 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit)) {
        trace("timeout_errno", errno);
        close(fd);
        return -1;
    }
    if (!connect(fd, (struct sockaddr *)&addr, sizeof addr)) return fd;
    trace("connect_errno", errno);
    close(fd);
    return -1;
}

static int command(const char *verb, const char *arg)
{
    if (verb) {
        char line[512];
        if (arg && strpbrk(arg, "\r\n")) return -1;
        int n = snprintf(line, sizeof line, "%s%s%s\r\n", verb, arg ? " " : "", arg ? arg : "");
        if (n <= 0 || (size_t)n >= sizeof line) return -1;
        for (int sent = 0; sent < n;) {
            int k = send(control, line + sent, n - sent, 0);
            if (k <= 0) { trace("send_errno", errno); return -1; }
            sent += k;
        }
    }
    for (int lines = 0; lines < 32; ++lines) {
        size_t i = 0;
        while (i < sizeof reply - 1) {
            if (recv(control, reply + i, 1, 0) != 1) { trace("recv_errno", errno); return -1; }
            if (reply[i++] == '\n') break;
        }
        if (reply[i-1] != '\n') return -1;
        reply[i] = 0;
        if (i >= 4 && reply[3] == ' ' && strspn(reply, "0123456789") == 3) {
            int code = atoi(reply);
            trace(verb ? verb : "response", code);
            return code;
        }
    }
    return -1;
}

static int transfer(const char *name, long long offset, char *buf, int cap)
{
    if (command("PASV", NULL) != 227) return -1;
    const char *p = strchr(reply, '(');
    unsigned hi, lo;
    if (!p || sscanf(p, "(%*u,%*u,%*u,%*u,%3u,%3u)", &hi, &lo) != 2 ||
        hi < 4 || hi > 255 || lo > 255) return -1;
    // Le canal de données reste sur le même hôte, quelle que soit la réponse PASV.
    int fd = dial(hi * 256 + lo);
    if (fd < 0) return -1;
    int total = -1;
    if (name) {
        char pos[32];
        snprintf(pos, sizeof pos, "%lld", offset);
        if (command("REST", pos) != 350) goto done;
    }
    int code = command(name ? "RETR" : "NLST", name);
    if (code != 150 && code != 125) goto done;
    total = 0;
    while (total < cap) {
        int n = recv(fd, buf + total, cap - total, 0);
        if (n < 0) { trace("data_errno", errno); total = -1; break; }
        if (!n) break;
        total += n;
    }
    if (total == cap) total = -1;
done:
    if (close(fd) || total < 0 || command(NULL, NULL) != 226) return -1;
    return total;
}

static int probe(void)
{
    if (command(NULL, NULL) != 220) return 0;
    int login = command("USER", "anonymous");
    if (login == 331) login = command("PASS", "anonymous@");
    if (login != 230 || command("TYPE", "I") != 200) return 0;
    char video[256] = {0}, path[32];
    int slot = -1, count = 0;
    for (int i = 0; i < 8; ++i) {
        snprintf(path, sizeof path, "/mnt/usb%d", i);
        trace("slot", i);
        int rc = command("CWD", path);
        if (rc == 550) continue;
        if (rc != 250) return 0;
        static char names[65537];
        int n = transfer(NULL, 0, names, sizeof names);
        if (n < 0 || memchr(names, 0, n)) return 0;
        names[n] = 0;
        int entries = 0;
        char *save = NULL;
        for (char *s = strtok_r(names, "\r\n", &save); s; s = strtok_r(NULL, "\r\n", &save)) {
            if (!strcmp(s, ".") || !strcmp(s, "..")) continue;
            entries++;
            const char *ext = strrchr(s, '.');
            if (!ext || (strcasecmp(ext, ".mp4") && strcasecmp(ext, ".mkv") &&
                strcasecmp(ext, ".avi") && strcasecmp(ext, ".mov") &&
                strcasecmp(ext, ".ts") && strcasecmp(ext, ".m4v"))) continue;
            if (strlen(s) >= sizeof video || strpbrk(s, "/\\") || s[0] == '-') return 0;
            strcpy(video, s);
            slot = i;
            count++;
        }
        trace("entries", entries);
    }
    trace("videos", count);
    if (count != 1) return 0;
    snprintf(path, sizeof path, "/mnt/usb%d", slot);
    if (command("CWD", path) != 250 || command("SIZE", video) != 213) return 0;
    long long size = strtoll(reply + 4, NULL, 10);
    if (size < 512) return 0;
    char last[257], block[513];
    if (transfer(video, size - 256, last, sizeof last) != 256 ||
        transfer(video, size - 512, block, sizeof block) != 512) return 0;
    int same = !memcmp(last, block + 256, 256);
    trace("overlap", same);
    return command("QUIT", NULL) == 221 && same;
}

int main(void)
{
#ifdef __ORBIS__
    if (mkdir("/data/ps4-kit", 0777) && errno != EEXIST) return 1;
    journal = fopen("/data/ps4-kit/usb-308.log", "w");
    if (!journal) return 1;
    const char *host = "127.0.0.1";
    int init = sceNetInit();
    trace("net_init", init);
#else
    journal = stdout;
    const char *host = getenv("PS4_IP");
#endif
    if (!host || inet_pton(AF_INET, host, &server) != 1) return 1;
    trace("begin", 14);
    control = dial(2121);
    int ok = control >= 0 && probe();
    if (control >= 0 && close(control)) ok = 0;
#ifdef __ORBIS__
    if (!init) sceNetTerm();
#endif
    trace("end", ok);
    fclose(journal);
    return ok ? 0 : 1;
}
