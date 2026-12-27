/* SPDX-License-Identifier: MIT */
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>

static int exec_sql(sqlite3 *db, const char *sql)
{
    char *message = NULL;
    int rc = sqlite3_exec(db, sql, NULL, NULL, &message);
    if (rc != SQLITE_OK && message) fprintf(stderr, "SQLite %d : %s\n", rc, message);
    sqlite3_free(message);
    return rc;
}

static int scalar(sqlite3 *db, const char *sql, const char *wanted)
{
    sqlite3_stmt *stmt = NULL;
    int ok = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
        sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *text = sqlite3_column_text(stmt, 0);
        ok = text && strcmp((const char *)text, wanted) == 0 &&
            sqlite3_step(stmt) == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    if (!ok) fprintf(stderr, "SQLite : résultat attendu %s pour %s\n", wanted, sql);
    return ok;
}

static int options(void)
{
    const char *required[] = {
        "THREADSAFE=1", "OMIT_LOAD_EXTENSION", "ENABLE_FTS3", "ENABLE_FTS4", "ENABLE_FTS5",
        "TEMP_STORE=3", "DEFAULT_MMAP_SIZE=0x10000000", "ENABLE_GEOPOLY",
        "ENABLE_RTREE", "ENABLE_COLUMN_METADATA", "ENABLE_DBSTAT_VTAB",
        "ENABLE_MATH_FUNCTIONS", "ENABLE_SESSION", "ENABLE_PREUPDATE_HOOK"
    };
    if (sqlite3_libversion_number() != SQLITE_VERSION_NUMBER ||
        strcmp(sqlite3_libversion(), "3.55.0") != 0 || !sqlite3_threadsafe() ||
        !sqlite3_vfs_find(NULL))
        return 0;
    for (size_t i = 0; i < sizeof(required) / sizeof(required[0]); ++i)
        if (!sqlite3_compileoption_used(required[i])) return 0;
    return 1;
}

static int transaction_test(sqlite3 *a, sqlite3 *b)
{
    if (!scalar(a, "PRAGMA mmap_size", "268435456") ||
        exec_sql(a, "CREATE TEMP TABLE temp_probe(v); INSERT INTO temp_probe VALUES(7)") != SQLITE_OK ||
        !scalar(a, "SELECT v FROM temp_probe", "7") ||
        !scalar(a, "SELECT file FROM pragma_database_list WHERE name='temp'", "") ||
        !scalar(a, "PRAGMA journal_mode=WAL", "wal") ||
        exec_sql(a, "PRAGMA synchronous=FULL; CREATE TABLE items(id INTEGER PRIMARY KEY, title TEXT NOT NULL)") != SQLITE_OK ||
        sqlite3_busy_timeout(b, 25) != SQLITE_OK ||
        exec_sql(a, "BEGIN IMMEDIATE; INSERT INTO items VALUES(1,'rollback')") != SQLITE_OK ||
        !scalar(b, "SELECT count(*) FROM items", "0") ||
        (exec_sql(b, "BEGIN IMMEDIATE") & 0xff) != SQLITE_BUSY ||
        exec_sql(a, "ROLLBACK") != SQLITE_OK ||
        exec_sql(b, "BEGIN IMMEDIATE; INSERT INTO items VALUES(1,'commit'); COMMIT") != SQLITE_OK ||
        !scalar(a, "SELECT title FROM items WHERE id=1", "commit"))
        return 0;
    if ((exec_sql(a, "INSERT INTO items VALUES(1,'duplicate')") & 0xff) != SQLITE_CONSTRAINT ||
        exec_sql(a, "SELECT invalid FROM nonexistent") == SQLITE_OK)
        return 0;
    return scalar(a, "SELECT count(*) FROM items", "1");
}

static int features(sqlite3 *db)
{
    if (!scalar(db, "SELECT json_extract('{\"a\":7}', '$.a')", "7") ||
        !scalar(db, "SELECT CAST(sqrt(81) AS INTEGER)", "9") ||
        exec_sql(db, "CREATE VIRTUAL TABLE docs USING fts5(body); INSERT INTO docs VALUES('alpha beta'),('gamma')") != SQLITE_OK ||
        !scalar(db, "SELECT count(*) FROM docs WHERE docs MATCH 'alpha'", "1") ||
        exec_sql(db, "CREATE VIRTUAL TABLE olddocs USING fts4(body); INSERT INTO olddocs VALUES('alpha beta')") != SQLITE_OK ||
        !scalar(db, "SELECT count(*) FROM olddocs WHERE olddocs MATCH 'beta'", "1") ||
        exec_sql(db, "CREATE VIRTUAL TABLE geo USING rtree(id,minx,maxx,miny,maxy); INSERT INTO geo VALUES(1,0,10,0,10)") != SQLITE_OK ||
        !scalar(db, "SELECT count(*) FROM geo WHERE minx<=5 AND maxx>=5 AND miny<=5 AND maxy>=5", "1") ||
        !scalar(db, "SELECT geopoly_contains_point('[[0,0],[10,0],[10,10],[0,10],[0,0]]',5,5)", "2") ||
        !scalar(db, "SELECT count(*)>0 FROM dbstat WHERE name='items'", "1"))
        return 0;
    sqlite3_session *session = NULL;
    int n = 0, ok = 0;
    void *changes = NULL;
    if (sqlite3session_create(db, "main", &session) == SQLITE_OK &&
        sqlite3session_attach(session, "items") == SQLITE_OK &&
        exec_sql(db, "INSERT INTO items VALUES(2,'session')") == SQLITE_OK &&
        sqlite3session_changeset(session, &n, &changes) == SQLITE_OK && n > 0 && changes)
        ok = 1;
    sqlite3_free(changes);
    if (session) sqlite3session_delete(session);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc != 4 || !options()) return 1;
    sqlite3 *a = NULL, *b = NULL;
    int rc = 2;
    if (sqlite3_open_v2(argv[1], &a, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, NULL) != SQLITE_OK ||
        sqlite3_open_v2(argv[1], &b, SQLITE_OPEN_READWRITE | SQLITE_OPEN_FULLMUTEX, NULL) != SQLITE_OK)
        goto done;
    if (!transaction_test(a, b)) { rc = 3; goto done; }
    if (!features(a)) { rc = 4; goto done; }
    if (sqlite3_close(b) != SQLITE_OK) { rc = 5; goto done; }
    b = NULL;
    if (exec_sql(a, "PRAGMA wal_checkpoint(TRUNCATE)") != SQLITE_OK ||
        !scalar(a, "PRAGMA integrity_check", "ok") ||
        sqlite3_close(a) != SQLITE_OK) { rc = 6; goto done; }
    a = NULL;
    if (sqlite3_open_v2(argv[1], &a, SQLITE_OPEN_READONLY | SQLITE_OPEN_FULLMUTEX, NULL) != SQLITE_OK ||
        !scalar(a, "SELECT count(*) FROM items", "2") ||
        !scalar(a, "SELECT title FROM items WHERE id=2", "session")) { rc = 7; goto done; }
    if ((sqlite3_open_v2(argv[2], &b, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) & 0xff) != SQLITE_CANTOPEN) {
        rc = 8; goto done;
    }
    sqlite3_close(b);
    b = NULL;
    if (sqlite3_open_v2(argv[3], &b, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK ||
        !scalar(b, "PRAGMA user_version", "7") ||
        !scalar(b, "SELECT value FROM old_items WHERE id=1", "older") ||
        !scalar(b, "PRAGMA integrity_check", "ok")) { rc = 9; goto done; }
    rc = 0;
    puts("PASS SQLite 3.55.0 : WAL, transactions/verrous, FTS/JSON/RTree/math/session et base ancienne");
done:
    sqlite3_close(b);
    sqlite3_close(a);
    return rc;
}
