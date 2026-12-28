/* SPDX-License-Identifier: MIT */
/* Test hote exclusivement : port local reserve, sans serveur ni donnees. */
#include <mysql.h>
#include <errmsg.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0), rc = 1;
    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t len = sizeof(local);
    if (fd < 0) return 1;
    if (bind(fd, (const struct sockaddr *)&local, len) ||
        getsockname(fd, (struct sockaddr *)&local, &len)) goto done;
    MYSQL *db = mysql_init(NULL);
    if (!db) goto done;
    unsigned int timeout = 2, protocol = MYSQL_PROTOCOL_TCP;
    my_bool tls = 1;
    if (!mysql_options(db, MYSQL_OPT_CONNECT_TIMEOUT, &timeout) &&
        !mysql_options(db, MYSQL_OPT_PROTOCOL, &protocol) &&
        !mysql_options(db, MYSQL_OPT_SSL_ENFORCE, &tls) &&
        !mysql_real_connect(db, "127.0.0.1", "fixture", "fixture", NULL,
                            ntohs(local.sin_port), NULL, 0) &&
        mysql_errno(db) == CR_CONNECTION_ERROR &&
        mysql_error(db)[0])
    {
        puts("MariaDB host reserved loopback port refused: PASS");
        rc = 0;
    }
    else
        fprintf(stderr, "Expected local refusal, code %u\n", mysql_errno(db));
    mysql_close(db);
    mysql_library_end();
done:
    if (close(fd)) rc = 1;
    return rc;
}
