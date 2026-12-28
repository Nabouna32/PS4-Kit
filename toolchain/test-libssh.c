/* SPDX-License-Identifier: MIT */
#include <libssh/libssh.h>
#include <libssh/sftp.h>
#include <stdio.h>
#include <string.h>
#ifndef __ORBIS__
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#include "ps4-kit-fd.h"
/* Internes au fournisseur statique : témoin local sans réseau. */
#ifdef __cplusplus
extern "C" {
#endif
int ssh_socket_set_nonblocking(int fd);
int ssh_socket_set_blocking(int fd);
#ifdef __cplusplus
}
#endif
#endif
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)

#ifndef __ORBIS__
static int mock_flags, mock_fdflags, mock_ignore, mock_closes;
static int control(int fd, int command, int argument)
{
    if (fd != 73) { errno=EBADF; return -1; }
    if (command==F_GETFL || command==F_GETFD) {
        if (argument!=0) { errno=EINVAL; return -1; }
        return command==F_GETFL ? mock_flags : mock_fdflags;
    }
    if (command==F_SETFL) {
        if (!mock_ignore) mock_flags=argument;
        return 0;
    }
    if (command==F_SETFD) { mock_fdflags=argument; return 0; }
    errno=EINVAL;
    return -1;
}
static int close_mock(int fd)
{
    if (fd!=73) { errno=EBADF; return -1; }
    mock_closes++;
    return 0;
}
static int check_fd_contract(void)
{
    int close_error=-1;
    mock_flags=O_APPEND; mock_fdflags=0; mock_ignore=0; mock_closes=0;
    REQUIRE(ps4_kit_fd_prepare_new_with(73,1,&close_error,control,close_mock)==73);
    REQUIRE(close_error==0 && mock_closes==0 && (mock_fdflags&FD_CLOEXEC));
    REQUIRE((mock_flags&(O_APPEND|O_NONBLOCK))==(O_APPEND|O_NONBLOCK));
    REQUIRE(ps4_kit_fd_set_nonblocking_with(73,0,control)==0);
    REQUIRE(mock_flags==O_APPEND);
    // Un setter qui annonce 0 mais ne modifie pas les flags doit être refusé.
    mock_ignore=1;
    REQUIRE(ps4_kit_fd_prepare_new_with(73,1,&close_error,control,close_mock)<0);
    REQUIRE(errno==EIO && mock_closes==1 && close_error==0 && mock_flags==O_APPEND);
    puts("PASS contrat FD : arg3=0, flags préservés, EIO et fermeture unique");
    return 0;
}
#endif

int main(int argc, char **argv)
{
    REQUIRE(argc==2);
    REQUIRE(ssh_init()==SSH_OK);
    REQUIRE(strstr(ssh_version(0),"0.12.2")!=NULL);
    ssh_session session=ssh_new();
    REQUIRE(session!=NULL);
    char *value=NULL;
    REQUIRE(ssh_options_get(session,SSH_OPTIONS_IDENTITY,&value)==SSH_ERROR);
    REQUIRE(ssh_options_set(session,SSH_OPTIONS_USER,NULL)==SSH_ERROR);
    REQUIRE(ssh_options_set(session,SSH_OPTIONS_HOST,"kit.invalid")==SSH_OK);
    REQUIRE(ssh_options_parse_config(session,NULL)==SSH_ERROR);
    REQUIRE(ssh_options_set(session,SSH_OPTIONS_USER,"fixture")==SSH_OK);
    REQUIRE(ssh_options_set(session,SSH_OPTIONS_SSH_DIR,argv[1])==SSH_OK);
    char hosts[512], global[512];
    int n=snprintf(hosts,sizeof(hosts),"%s/known_hosts",argv[1]);
    REQUIRE(n>0 && (size_t)n<sizeof(hosts));
    n=snprintf(global,sizeof(global),"%s/known_hosts_global",argv[1]);
    REQUIRE(n>0 && (size_t)n<sizeof(global));
    REQUIRE(ssh_options_set(session,SSH_OPTIONS_KNOWNHOSTS,hosts)==SSH_OK);
    REQUIRE(ssh_options_set(session,SSH_OPTIONS_GLOBAL_KNOWNHOSTS,global)==SSH_OK);
    REQUIRE(ssh_options_get(session,SSH_OPTIONS_KNOWNHOSTS,&value)==SSH_OK);
    REQUIRE(strcmp(value,hosts)==0);
    ssh_string_free_char(value);

    // Clé éphémère créée en mémoire exclusivement pour le témoin.
    ssh_key key=NULL, imported=NULL;
    char *encoded=NULL;
    REQUIRE(ssh_pki_generate_key(SSH_KEYTYPE_ED25519,NULL,&key)==SSH_OK);
    REQUIRE(ssh_pki_export_pubkey_base64(key,&encoded)==SSH_OK);
    REQUIRE(ssh_pki_import_pubkey_base64(encoded,SSH_KEYTYPE_ED25519,&imported)==SSH_OK);
    REQUIRE(ssh_key_cmp(key,imported,SSH_KEY_CMP_PUBLIC)==0);
    unsigned char *hash=NULL;
    size_t hashlen=0;
    REQUIRE(ssh_get_publickey_hash(imported,SSH_PUBLICKEY_HASH_SHA256,&hash,&hashlen)==SSH_OK);
    REQUIRE(hashlen==32);
    ssh_clean_pubkey_hash(&hash);
    FILE *f=fopen(hosts,"wb");
    REQUIRE(f!=NULL);
    REQUIRE(fprintf(f,"kit.invalid ssh-ed25519 %s\n",encoded)>0 && fclose(f)==0);
    f=fopen(global,"wb");
    REQUIRE(f!=NULL && fclose(f)==0);
    REQUIRE(ssh_session_has_known_hosts_entry(session)==SSH_KNOWN_HOSTS_OK);
    struct ssh_knownhosts_entry *entry=NULL;
    char line[2048];
    n=snprintf(line,sizeof(line),"kit.invalid ssh-ed25519 %s",encoded);
    REQUIRE(n>0 && (size_t)n<sizeof(line));
    REQUIRE(ssh_known_hosts_parse_line("kit.invalid",line,&entry)==SSH_OK);
    REQUIRE(entry!=NULL && ssh_key_cmp(entry->publickey,imported,SSH_KEY_CMP_PUBLIC)==0);
    ssh_knownhosts_entry_free(entry);
    ssh_string_free_char(encoded);
    ssh_key_free(imported);
    ssh_key_free(key);

    // Liaison effective du sous-système SFTP, sans connexion ni authentification.
    sftp_session (*volatile sftp_entry)(ssh_session)=sftp_new;
    REQUIRE(sftp_entry!=NULL);
#ifndef __ORBIS__
    REQUIRE(check_fd_contract()==0);
    int pair[2];
    REQUIRE(socketpair(AF_UNIX,SOCK_STREAM,0,pair)==0);
    REQUIRE(ps4_kit_fd_set_inheritable(pair[0],0)==0);
    REQUIRE(fcntl(pair[0],F_GETFD,0)&FD_CLOEXEC);
    REQUIRE(ssh_socket_set_nonblocking(pair[0])==0);
    REQUIRE(fcntl(pair[0],F_GETFL,0)&O_NONBLOCK);
    REQUIRE(ssh_socket_set_blocking(pair[0])==0);
    REQUIRE((fcntl(pair[0],F_GETFL,0)&O_NONBLOCK)==0);
    REQUIRE(close(pair[0])==0 && close(pair[1])==0);
#endif
    ssh_free(session);
    REQUIRE(ssh_finalize()==SSH_OK);
    puts("PASS libssh 0.12.2 : configuration explicite, clé mémoire, entrée hôte et SFTP lié, sans connexion");
    return 0;
}
