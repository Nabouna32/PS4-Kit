/* SPDX-License-Identifier: MIT */
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>

static int exec(sqlite3 *db, const char *sql)
{
    int rc = sqlite3_exec(db, sql, NULL, NULL, NULL);
    if (rc != SQLITE_OK) fprintf(stderr, "SQLite %d: %s\n", rc, sqlite3_errmsg(db));
    return rc == SQLITE_OK;
}

static int scalar(sqlite3 *db, const char *sql, const char *expected)
{
    sqlite3_stmt *stmt = NULL;
    int match = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
        sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *text = sqlite3_column_text(stmt, 0);
        match = text && !strcmp((const char *)text, expected) && sqlite3_step(stmt) == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    return match;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    int old = !strcmp(argv[1], "create") || !strcmp(argv[1], "verify");
    if (strcmp(sqlite3_libversion(), old ? "3.39.4" : "3.55.0")) return 3;
    int create = !strcmp(argv[1], "create");
    sqlite3 *db = NULL;
    int ok = sqlite3_open_v2(argv[2], &db, SQLITE_OPEN_READWRITE |
                             (create ? SQLITE_OPEN_CREATE : 0), NULL) == SQLITE_OK;
    if (ok && create)
        ok = exec(db, "PRAGMA user_version=7; CREATE TABLE items(id INTEGER PRIMARY KEY, title TEXT NOT NULL); INSERT INTO items VALUES(1,'old')");
    else if (ok && !old)
        ok = scalar(db, "PRAGMA integrity_check", "ok") &&
             scalar(db, "PRAGMA user_version", "7") && scalar(db, "SELECT title FROM items WHERE id=1", "old") &&
             scalar(db, "PRAGMA journal_mode=WAL", "wal") &&
             exec(db, "BEGIN IMMEDIATE; INSERT INTO items VALUES(2,'new'); COMMIT") &&
             scalar(db, "SELECT title FROM items WHERE id=2", "new") &&
             exec(db, "PRAGMA wal_checkpoint(TRUNCATE)");
    else if (ok)
        ok = scalar(db, "PRAGMA integrity_check", "ok") &&
             scalar(db, "PRAGMA user_version", "7") &&
             scalar(db, "SELECT title FROM items WHERE id=1", "old") &&
             scalar(db, "SELECT title FROM items WHERE id=2", "new");
    if (sqlite3_close(db) != SQLITE_OK) ok = 0;
    if (ok) printf("SQLite %s : %s OK\n", sqlite3_libversion(), argv[1]);
    return ok ? 0 : 1;
}
