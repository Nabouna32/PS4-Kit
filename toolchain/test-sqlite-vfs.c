/* SPDX-License-Identifier: MIT */
/* Test hôte du contrat SQLite Orbis, uniquement sur fichiers synthétiques. */
#define _POSIX_C_SOURCE 200809L
#include <sqlite3.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *stat_zero_path;
static int hide_fstat, fail_fstat, path_failure, unavailable_calls;
static int stat_calls, fstat_calls;
static int (*real_stat)(const char *, struct stat *);
static int (*real_fstat)(int, struct stat *);

static int mock_stat(const char *path, struct stat *info)
{
    if (stat_zero_path && !strcmp(path, stat_zero_path)) {
        ++stat_calls;
        if (path_failure) { errno = EIO; return -1; }
        int rc = real_stat(path, info);
        if (!rc) info->st_ino = 0;
        return rc;
    }
    return real_stat(path, info);
}

static int mock_fstat(int fd, struct stat *info)
{
    ++fstat_calls;
    if (fail_fstat) { errno = EIO; return -1; }
    int rc = real_fstat(fd, info);
    if (!rc && hide_fstat) info->st_ino = 0;
    return rc;
}

static int mock_lstat(const char *path, struct stat *info)
{
    (void)path; (void)info;
    ++unavailable_calls;
    errno = ENOSYS;
    return -1;
}

static ssize_t mock_readlink(const char *path, char *out, size_t count)
{
    (void)path; (void)out; (void)count;
    ++unavailable_calls;
    errno = ENOSYS;
    return -1;
}

static int sql(sqlite3 *db, const char *stmt)
{
    int rc = sqlite3_exec(db, stmt, NULL, NULL, NULL);
    if (rc != SQLITE_OK) fprintf(stderr, "SQL rc=%d: %s\n", rc, sqlite3_errmsg(db));
    return rc;
}

static int moved(sqlite3 *db, int expected)
{
    int value = -1;
    return sqlite3_file_control(db, "main", SQLITE_FCNTL_HAS_MOVED, &value) == SQLITE_OK && value == expected;
}

/* POSIX locks are process-wide. A separate process must be unable to take
 * SQLite's reserved-byte write lock while its owning connection is active. */
static int locked_elsewhere(const char *path)
{
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        int fd = open(path, O_RDWR);
        if (fd < 0) _exit(3);
        struct flock lock = {0};
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        lock.l_start = (off_t)0x40000001;
        lock.l_len = 1;
        int rc = fcntl(fd, F_SETLK, &lock);
        int err = errno;
        close(fd);
        _exit(rc == -1 && (err == EACCES || err == EAGAIN) ? 0 : 4);
    }
    int status;
    return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "VFS test failed at %d: %s\n", __LINE__, #expr); return 1; } } while (0)

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] != '/') return 2;
    char a[4096], b[4096], old[4096], link[4096];
    CHECK(snprintf(a, sizeof(a), "%s/a.db", argv[1]) < (int)sizeof(a));
    CHECK(snprintf(b, sizeof(b), "%s/b.db", argv[1]) < (int)sizeof(b));
    CHECK(snprintf(old, sizeof(old), "%s/old.db", argv[1]) < (int)sizeof(old));
    CHECK(snprintf(link, sizeof(link), "%s/link.db", argv[1]) < (int)sizeof(link));
    sqlite3_vfs *vfs = sqlite3_vfs_find("unix");
    CHECK(vfs && vfs->iVersion >= 3);
    real_stat = (int (*)(const char *, struct stat *))vfs->xGetSystemCall(vfs, "stat");
    real_fstat = (int (*)(int, struct stat *))vfs->xGetSystemCall(vfs, "fstat");
    CHECK(real_stat && real_fstat);
    CHECK(vfs->xSetSystemCall(vfs, "stat", (sqlite3_syscall_ptr)mock_stat) == SQLITE_OK);
    CHECK(vfs->xSetSystemCall(vfs, "fstat", (sqlite3_syscall_ptr)mock_fstat) == SQLITE_OK);
    CHECK(vfs->xSetSystemCall(vfs, "lstat", (sqlite3_syscall_ptr)mock_lstat) == SQLITE_OK);
    CHECK(vfs->xSetSystemCall(vfs, "readlink", (sqlite3_syscall_ptr)mock_readlink) == SQLITE_OK);
    sqlite3 *db_a = NULL, *db_b = NULL, *failed = NULL;
    int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
    CHECK(sqlite3_open_v2(a, &db_a, flags, "unix") == SQLITE_OK);
    CHECK(sqlite3_open_v2(b, &db_b, flags, "unix") == SQLITE_OK);
    CHECK(sql(db_a, "CREATE TABLE t(v); INSERT INTO t VALUES(1); BEGIN IMMEDIATE") == SQLITE_OK);
    CHECK(sql(db_b, "CREATE TABLE t(v); INSERT INTO t VALUES(2); BEGIN IMMEDIATE") == SQLITE_OK);
    CHECK(unavailable_calls == 0);
    CHECK(locked_elsewhere(a) && locked_elsewhere(b));

    stat_zero_path = a;
    CHECK(moved(db_a, 0));
    CHECK(stat_calls && fstat_calls && locked_elsewhere(a));
    CHECK(moved(db_a, 0) && locked_elsewhere(a));
    path_failure = 1;
    CHECK(moved(db_a, 1));
    path_failure = 0;
    CHECK(rename(a, old) == 0 && rename(b, a) == 0);
    CHECK(moved(db_a, 1)); /* Different inode even if file lengths match. */
    CHECK(locked_elsewhere(old) && locked_elsewhere(a));

    /* Failure to identify the probe's descriptor must not unlock the
     * unrelated inode now occupying that pathname. */
    hide_fstat = 1;
    CHECK(moved(db_a, 1));
    hide_fstat = 0;
    CHECK(locked_elsewhere(old) && locked_elsewhere(a));
    int calls = fstat_calls;
    CHECK(moved(db_a, 1) && fstat_calls == calls);
    CHECK(sqlite3_open_v2(old, &failed, flags, "unix") != SQLITE_OK);
    CHECK(sqlite3_extended_errcode(failed) == SQLITE_IOERR_FSTAT);
    CHECK(sqlite3_close(failed) == SQLITE_OK);
    CHECK(locked_elsewhere(old) && locked_elsewhere(a));

    CHECK(rename(a, b) == 0 && rename(old, a) == 0);
    stat_zero_path = NULL;
    CHECK(sql(db_a, "ROLLBACK") == SQLITE_OK);
    CHECK(sqlite3_close(db_a) == SQLITE_OK);
    CHECK(locked_elsewhere(b));
    CHECK(sql(db_b, "ROLLBACK") == SQLITE_OK);
    CHECK(sqlite3_close(db_b) == SQLITE_OK);
    CHECK(sqlite3_open_v2(a, &db_a, flags, "unix") == SQLITE_OK);
    CHECK(sql(db_a, "BEGIN IMMEDIATE") == SQLITE_OK);

    /* A newly opened main DB with a zero descriptor inode is rejected;
     * no process lock on an existing inode may be lost. */
    hide_fstat = 1;
    stat_zero_path = a;
    CHECK(sqlite3_open_v2(a, &failed, flags, "unix") != SQLITE_OK);
    CHECK(sqlite3_extended_errcode(failed) == SQLITE_IOERR_FSTAT);
    CHECK(sqlite3_close(failed) == SQLITE_OK);
    hide_fstat = 0;
    stat_zero_path = NULL;
    CHECK(locked_elsewhere(a));
    CHECK(sql(db_a, "ROLLBACK") == SQLITE_OK);
    CHECK(sqlite3_close(db_a) == SQLITE_OK);
    CHECK(sqlite3_open_v2(a, &db_a, flags, "unix") == SQLITE_OK);
    CHECK(sql(db_a, "BEGIN IMMEDIATE") == SQLITE_OK);
    stat_zero_path = a;
    fail_fstat = 1;
    CHECK(moved(db_a, 1));
    fail_fstat = 0;
    stat_zero_path = NULL;
    CHECK(locked_elsewhere(a));
    CHECK(sql(db_a, "ROLLBACK") == SQLITE_OK);
    CHECK(sqlite3_close(db_a) == SQLITE_OK);

    /* No lstat/readlink capability means explicit NOFOLLOW for all path
     * components cannot be promised. Leaf symlink also must be refused. */
    CHECK(sqlite3_open_v2(a, &failed, flags | SQLITE_OPEN_NOFOLLOW, "unix") != SQLITE_OK);
    CHECK(sqlite3_extended_errcode(failed) == SQLITE_CANTOPEN_SYMLINK);
    CHECK(sqlite3_close(failed) == SQLITE_OK);
    CHECK(symlink(a, link) == 0);
    CHECK(sqlite3_open_v2(link, &failed, flags, "unix") != SQLITE_OK);
    CHECK(sqlite3_close(failed) == SQLITE_OK);
    CHECK(unavailable_calls == 0);
    CHECK(vfs->xSetSystemCall(vfs, NULL, NULL) == SQLITE_OK);
    CHECK(sqlite3_shutdown() == SQLITE_OK);
    puts("SQLite VFS : identité réelle, ENOSYS et ambiguïtés refusées, verrous deux inodes conservés.");
    return 0;
}
