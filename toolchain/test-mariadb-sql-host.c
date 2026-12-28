/* SPDX-License-Identifier: MIT */
/* Témoin SQL hôte uniquement : serveur privé éphémère, compte et données fictifs. */
#include <mariadb/mysql.h>
#include <mariadb/errmsg.h>
#include <mariadb/mysqld_error.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "SQL fixture failed: %s (%d)\n", #expr, __LINE__); exit(1); } } while (0)
static const char user[] = "kit_fixture";
static const char password[] = "synthetic-only-pass";
static const char schema[] = "kit_fixture";

static MYSQL *new_client(const char *ca)
{
    MYSQL *db = mysql_init(NULL);
    CHECK(db);
    unsigned int timeout = 3, protocol = MYSQL_PROTOCOL_TCP, local_infile = 0;
    my_bool tls = 1, verify = 1, reconnect = 0;
    CHECK(mysql_ssl_set(db, NULL, NULL, ca, NULL, NULL) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_SSL_ENFORCE, &tls) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &verify) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_CONNECT_TIMEOUT, &timeout) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_READ_TIMEOUT, &timeout) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_WRITE_TIMEOUT, &timeout) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_PROTOCOL, &protocol) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_RECONNECT, &reconnect) == 0);
    CHECK(mysql_options(db, MYSQL_OPT_LOCAL_INFILE, &local_infile) == 0);
    return db;
}

static void rejected(const char *host, unsigned port, const char *ca, const char *pass,
                     unsigned expected, const char *label)
{
    MYSQL *db = new_client(ca);
    CHECK(!mysql_real_connect(db, host, user, pass, NULL, port, NULL, 0));
    const unsigned code = mysql_errno(db);
    printf("%s refused: %u\n", label, code);
    CHECK(code == expected && mysql_error(db)[0]);
    mysql_close(db);
}

static MYSQL *connected(unsigned port, const char *ca, unsigned long flags)
{
    MYSQL *db = new_client(ca);
    if (!mysql_real_connect(db, "127.0.0.1", user, password, NULL, port, NULL, flags))
    {
        fprintf(stderr, "SQL fixture connection failed: %u\n", mysql_errno(db));
        exit(1);
    }
    CHECK(mysql_get_ssl_cipher(db) && mysql_get_ssl_cipher(db)[0]);
    CHECK(mysql_get_server_info(db) && strstr(mysql_get_server_info(db), "11.8.6-MariaDB"));
    CHECK(mysql_set_character_set(db, "utf8") == 0);
    CHECK(mysql_set_character_set(db, "utf8mb4") == 0);
    CHECK(mysql_select_db(db, schema) == 0);
    CHECK(mysql_ping(db) == 0);
    return db;
}

static void query(MYSQL *db, const char *sql)
{
    if (mysql_real_query(db, sql, (unsigned long)strlen(sql)))
    {
        fprintf(stderr, "SQL fixture query failed: %u\n", mysql_errno(db));
        exit(1);
    }
}

static void scalar(MYSQL *db, const char *sql, const char *expected)
{
    query(db, sql);
    MYSQL_RES *res = mysql_store_result(db);
    CHECK(res && mysql_num_fields(res) == 1 && mysql_num_rows(res) == 1);
    MYSQL_ROW row = mysql_fetch_row(res);
    CHECK(row && row[0] && strcmp(row[0], expected) == 0 && !mysql_fetch_row(res));
    mysql_free_result(res);
}

static void prepared(MYSQL *db)
{
    MYSQL_STMT *stmt = mysql_stmt_init(db);
    MYSQL_BIND input, output;
    int32_t arg = 40, result = 0;
    memset(&input, 0, sizeof(input));
    memset(&output, 0, sizeof(output));
    CHECK(stmt);
    CHECK(mysql_stmt_prepare(stmt, "SELECT ? + 2", 12) == 0);
    input.buffer_type = MYSQL_TYPE_LONG;
    input.buffer = &arg;
    output.buffer_type = MYSQL_TYPE_LONG;
    output.buffer = &result;
    CHECK(mysql_stmt_bind_param(stmt, &input) == 0);
    CHECK(mysql_stmt_execute(stmt) == 0);
    CHECK(mysql_stmt_bind_result(stmt, &output) == 0);
    CHECK(mysql_stmt_fetch(stmt) == 0 && result == 42);
    CHECK(mysql_stmt_fetch(stmt) == MYSQL_NO_DATA);
    CHECK(mysql_stmt_close(stmt) == 0);
}

int main(int argc, char **argv)
{
    CHECK(argc == 5 && mysql_get_client_version() == 30412UL);
    char *end = NULL;
    unsigned long port = strtoul(argv[1], &end, 10);
    CHECK(end && !*end && port >= 1024 && port <= 65535);
    const char *ca = argv[2], *wrong_ca = argv[3], *mode = argv[4];
    CHECK(mysql_library_init(0, NULL, NULL) == 0);
    if (strcmp(mode, "no-tls") == 0)
    {
        rejected("127.0.0.1", (unsigned)port, ca, password, CR_SSL_CONNECTION_ERROR,
                 "server without TLS");
        mysql_library_end();
        return 0;
    }
    CHECK(strcmp(mode, "tls") == 0);
    MYSQL *db = connected((unsigned)port, ca, 0);
    char port_text[16];
    snprintf(port_text, sizeof(port_text), "%lu", port);
    scalar(db, "SELECT @@port", port_text);
    scalar(db, "SELECT DATABASE()", schema);
    query(db, "SET SESSION sql_mode=(SELECT REPLACE(@@SESSION.sql_mode,'ONLY_FULL_GROUP_BY',''))");
    query(db, "CREATE TABLE kit_rows (id BIGINT AUTO_INCREMENT PRIMARY KEY, label VARCHAR(100) CHARACTER SET utf8mb4, qty INT)");
    CHECK(mysql_autocommit(db, 0) == 0);
    query(db, "INSERT INTO kit_rows(label,qty) VALUES ('rollback',1)");
    CHECK(mysql_rollback(db) == 0);
    scalar(db, "SELECT COUNT(*) FROM kit_rows", "0");
    const char label[] = "Témoin 'Unicode' ☃";
    char escaped[2 * sizeof(label)], sql[256];
    unsigned long n = mysql_real_escape_string(db, escaped, label, sizeof(label) - 1);
    CHECK(n > sizeof(label) - 1 && n < sizeof(escaped));
    CHECK(snprintf(sql, sizeof(sql), "INSERT INTO kit_rows(label,qty) VALUES ('%s',42)", escaped) > 0);
    query(db, sql);
    unsigned long long id = mysql_insert_id(db);
    CHECK(id > 0 && mysql_commit(db) == 0 && mysql_autocommit(db, 1) == 0);
    query(db, "SELECT id,label,qty,NULL FROM kit_rows");
    MYSQL_RES *res = mysql_store_result(db);
    CHECK(res && mysql_num_rows(res) == 1 && mysql_num_fields(res) == 4);
    MYSQL_FIELD *fields = mysql_fetch_fields(res);
    MYSQL_ROW row = mysql_fetch_row(res);
    unsigned long *lengths = mysql_fetch_lengths(res);
    CHECK(fields && fields[0].type == MYSQL_TYPE_LONGLONG && row && lengths);
    CHECK(strtoull(row[0], NULL, 10) == id && lengths[1] == sizeof(label) - 1 &&
          !memcmp(row[1], label, lengths[1]) && strcmp(row[2], "42") == 0 && row[3] == NULL);
    CHECK(!mysql_fetch_row(res));
    mysql_free_result(res);
    res = mysql_list_dbs(db, schema);
    CHECK(res && mysql_num_rows(res) == 1);
    mysql_free_result(res);
    res = mysql_list_tables(db, "kit_rows");
    CHECK(res && mysql_num_rows(res) == 1);
    mysql_free_result(res);
    prepared(db);
    CHECK(mysql_query(db, "SELECT * FROM kit_missing") != 0 && mysql_errno(db) == ER_NO_SUCH_TABLE);
    mysql_close(db);
    db = connected((unsigned)port, ca, CLIENT_COMPRESS);
    scalar(db, "SELECT COUNT(*) FROM kit_rows", "1");
    query(db, "SHOW SESSION STATUS LIKE 'Compression'");
    res = mysql_store_result(db);
    CHECK(res && mysql_num_rows(res) == 1 && mysql_num_fields(res) == 2);
    row = mysql_fetch_row(res);
    CHECK(row && row[1] && strcmp(row[1], "ON") == 0);
    mysql_free_result(res);
    mysql_close(db);
    rejected("127.0.0.1", (unsigned)port, wrong_ca, password, CR_SSL_CONNECTION_ERROR, "unrelated CA");
    rejected("localhost", (unsigned)port, ca, password, CR_SSL_CONNECTION_ERROR, "wrong host name");
    rejected("127.0.0.1", (unsigned)port, ca, "synthetic-wrong-password", ER_ACCESS_DENIED_ERROR, "wrong credentials");
    mysql_library_end();
    puts("SQL fixture TLS: connection, UTF8, SQL results/types, transactions, prepared query, compressed reconnect: PASS");
    return 0;
}
