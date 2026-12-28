/* SPDX-License-Identifier: MIT */
#ifdef PS4KIT_MARIADB_NAMESPACED
#include <mariadb/mysql.h>
#include <mariadb/mysql/client_plugin.h>
#include <mariadb/mariadb_dyncol.h>
#include <mariadb/errmsg.h>
#else
#include <mysql.h>
#include <mysql/client_plugin.h>
#include <mariadb_dyncol.h>
#include <errmsg.h>
#endif
#include <string.h>
#include <stdio.h>
#define REF_API(name) do { __typeof__(&name) volatile symbol = &name; CHECK(symbol != NULL); } while (0)
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "MariaDB witness failed: %s\n", #c); return 1; } } while (0)
int main(void)
{
    CHECK(mysql_get_client_version() == 30412UL);
    CHECK(strcmp(mysql_get_client_info(), "3.4.12") == 0);
    CHECK(mysql_library_init(0, NULL, NULL) == 0);
    CHECK(mysql_thread_safe());
    MYSQL *db = mysql_init(NULL);
    CHECK(db);
    unsigned int timeout = 2, actual = 0, local = 1, protocol = MYSQL_PROTOCOL_TCP;
    my_bool reconnect = 0, actual_reconnect = 1;
    my_bool verify = 0, require_tls = 1;
    CHECK(mysql_options(db, MYSQL_OPT_CONNECT_TIMEOUT, &timeout) == 0);
    CHECK(mysql_get_option(db, MYSQL_OPT_CONNECT_TIMEOUT, &actual) == 0 && actual == timeout);
    CHECK(mysql_options(db, MYSQL_OPT_READ_TIMEOUT, &timeout) == 0);
    CHECK(mysql_get_option(db, MYSQL_OPT_READ_TIMEOUT, &actual) == 0 && actual == timeout);
    CHECK(mysql_options(db, MYSQL_OPT_WRITE_TIMEOUT, &timeout) == 0);
    CHECK(mysql_get_option(db, MYSQL_OPT_WRITE_TIMEOUT, &actual) == 0 && actual == timeout);
    CHECK(mysql_options(db, MYSQL_OPT_PROTOCOL, &protocol) == 0);
    CHECK(mysql_get_option(db, MYSQL_OPT_PROTOCOL, &actual) == 0 && actual == protocol);
    CHECK(mysql_options(db, MYSQL_OPT_RECONNECT, &reconnect) == 0);
    CHECK(mysql_get_option(db, MYSQL_OPT_RECONNECT, &actual_reconnect) == 0 && !actual_reconnect);
    CHECK(mysql_get_option(db, MYSQL_OPT_LOCAL_INFILE, &local) == 0 && local == 0);
    CHECK(mysql_get_option(db, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &verify) == 0 && verify);
    CHECK(mysql_options(db, MYSQL_OPT_SSL_ENFORCE, &require_tls) == 0);
    require_tls = 0;
    CHECK(mysql_get_option(db, MYSQL_OPT_SSL_ENFORCE, &require_tls) == 0 && require_tls);
    CHECK(mysql_client_find_plugin(db, "mysql_native_password", MYSQL_CLIENT_AUTHENTICATION_PLUGIN));
    CHECK(mysql_client_find_plugin(db, "caching_sha2_password", MYSQL_CLIENT_AUTHENTICATION_PLUGIN));
    CHECK(mysql_client_find_plugin(db, "client_ed25519", MYSQL_CLIENT_AUTHENTICATION_PLUGIN));
    CHECK(mysql_client_find_plugin(db, "pvio_socket", MARIADB_CLIENT_PVIO_PLUGIN));
    CHECK(mysql_client_find_plugin(db, "zstd", MARIADB_CLIENT_COMPRESSION_PLUGIN));
    CHECK(!mysql_client_find_plugin(db, "mysql_clear_password", MYSQL_CLIENT_AUTHENTICATION_PLUGIN));
    CHECK(mysql_errno(db) == CR_AUTH_PLUGIN_CANNOT_LOAD);
    CHECK(strstr(mysql_error(db), "dynamic client plugins unsupported") != NULL);
    /* Vérifie la fermeture des API ordinaires, sans invoquer le serveur. */
    REF_API(mysql_real_connect);
    REF_API(mysql_get_server_info);
    REF_API(mysql_get_server_version);
    REF_API(mysql_set_character_set);
    REF_API(mysql_select_db);
    REF_API(mysql_real_query);
    REF_API(mysql_store_result);
    REF_API(mysql_fetch_row);
    REF_API(mysql_fetch_fields);
    REF_API(mysql_fetch_lengths);
    REF_API(mysql_num_rows);
    REF_API(mysql_num_fields);
    REF_API(mysql_free_result);
    REF_API(mysql_list_dbs);
    REF_API(mysql_list_tables);
    REF_API(mysql_autocommit);
    REF_API(mysql_commit);
    REF_API(mysql_rollback);
    REF_API(mysql_ping);
    REF_API(mysql_insert_id);
    const char original[] = "A'B\\C";
    char escaped[2 * sizeof(original)];
    CHECK(mysql_real_escape_string(db, escaped, original, sizeof(original) - 1) == 7);
    CHECK(strcmp(escaped, "A\\'B\\\\C") == 0);
    CHECK(mysql_character_set_name(db) && mysql_character_set_name(db)[0]);
    MYSQL_STMT *stmt = mysql_stmt_init(db);
    CHECK(stmt);
    CHECK(mysql_stmt_close(stmt) == 0);
    DYNAMIC_COLUMN packed;
    DYNAMIC_COLUMN_VALUE in, decoded;
    unsigned int key = 7, count = 0;
    memset(&packed, 0, sizeof(packed));
    memset(&in, 0, sizeof(in));
    memset(&decoded, 0, sizeof(decoded));
    in.type = DYN_COL_INT;
    in.x.long_value = -42;
    CHECK(mariadb_dyncol_create_many_num(&packed, 1, &key, &in, 1) == ER_DYNCOL_OK);
    CHECK(mariadb_dyncol_column_count(&packed, &count) == ER_DYNCOL_OK && count == 1);
    CHECK(mariadb_dyncol_get_num(&packed, key, &decoded) == ER_DYNCOL_OK);
    CHECK(decoded.type == DYN_COL_INT && decoded.x.long_value == -42);
    mariadb_dyncol_free(&packed);
    mysql_close(db);
    mysql_library_end();
    puts("MariaDB static client API, ordinary SQL linkage, TLS/timeouts, builtin plugins and local escaping: PASS");
    return 0;
}
