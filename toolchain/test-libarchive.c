/* SPDX-License-Identifier: MIT */
#include <archive.h>
#include <archive_entry.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
static const char payload[]="Archive synthétique originale : texte Unicode café.\n";

static int verify(struct archive *reader)
{
    struct archive_entry *entry=NULL;
    char data[sizeof(payload)]={0};
    REQUIRE(archive_read_next_header(reader,&entry)==ARCHIVE_OK);
    REQUIRE(entry && !strcmp(archive_entry_pathname(entry),"sample.txt"));
    REQUIRE(archive_entry_size(entry)==(la_int64_t)(sizeof(payload)-1));
    REQUIRE(archive_entry_filetype(entry)==AE_IFREG);
    size_t read=0;
    while(read<sizeof(payload)-1) {
        la_ssize_t n=archive_read_data(reader,data+read,sizeof(payload)-1-read);
        REQUIRE(n>0);
        read+=(size_t)n;
    }
    REQUIRE(!memcmp(data,payload,sizeof(payload)-1));
    REQUIRE(archive_read_data(reader,data,sizeof(data))==0);
    REQUIRE(archive_read_next_header(reader,&entry)==ARCHIVE_EOF);
    REQUIRE(archive_read_close(reader)==ARCHIVE_OK);
    REQUIRE(archive_read_free(reader)==ARCHIVE_OK);
    return 0;
}
static int roundtrip(int filter, int zip)
{
    unsigned char *buffer=(unsigned char*)malloc(65536);
    REQUIRE(buffer!=NULL);
    struct archive *writer=archive_write_new();
    REQUIRE(writer!=NULL);
    REQUIRE((zip?archive_write_set_format_zip(writer):archive_write_set_format_pax_restricted(writer))==ARCHIVE_OK);
    REQUIRE(archive_write_add_filter(writer,filter)==ARCHIVE_OK);
    size_t used=0;
    REQUIRE(archive_write_open_memory(writer,buffer,65536,&used)==ARCHIVE_OK);
    struct archive_entry *entry=archive_entry_new();
    REQUIRE(entry!=NULL);
    archive_entry_set_pathname(entry,"sample.txt");
    archive_entry_set_size(entry,sizeof(payload)-1);
    archive_entry_set_filetype(entry,AE_IFREG);
    archive_entry_set_perm(entry,0644);
    archive_entry_set_mtime(entry,0,0);
    REQUIRE(archive_write_header(writer,entry)==ARCHIVE_OK);
    REQUIRE(archive_write_data(writer,payload,sizeof(payload)-1)==(la_ssize_t)(sizeof(payload)-1));
    archive_entry_free(entry);
    REQUIRE(archive_write_close(writer)==ARCHIVE_OK);
    REQUIRE(archive_write_free(writer)==ARCHIVE_OK && used>0);
    struct archive *reader=archive_read_new();
    REQUIRE(reader!=NULL);
    REQUIRE((zip?archive_read_support_format_zip(reader):archive_read_support_format_tar(reader))==ARCHIVE_OK);
    REQUIRE(archive_read_support_filter_by_code(reader,filter)==ARCHIVE_OK);
    REQUIRE(archive_read_open_memory(reader,buffer,used)==ARCHIVE_OK);
    REQUIRE(archive_filter_code(reader,0)==filter);
    REQUIRE(verify(reader)==0);
    free(buffer);
    printf("PASS archive mémoire filtre=%d zip=%d, %zu octets\n",filter,zip,used);
    return 0;
}
int main(int argc, char **argv)
{
    REQUIRE(archive_version_number()==3008012 && ARCHIVE_VERSION_NUMBER==3008012);
    const int filters[]={ARCHIVE_FILTER_NONE,ARCHIVE_FILTER_GZIP,ARCHIVE_FILTER_BZIP2,ARCHIVE_FILTER_XZ,ARCHIVE_FILTER_ZSTD};
    for(size_t i=0;i<sizeof(filters)/sizeof(filters[0]);i++) REQUIRE(roundtrip(filters[i],0)==0);
    REQUIRE(roundtrip(ARCHIVE_FILTER_NONE,1)==0);
    /* Filtre non disponible : diagnostic de capacité, aucune lecture ni lancement. */
    struct archive *unavailable=archive_read_new();
    REQUIRE(unavailable!=NULL);
    REQUIRE(archive_read_support_filter_lz4(unavailable)==ARCHIVE_WARN);
    REQUIRE(archive_error_string(unavailable)!=NULL &&
            strstr(archive_error_string(unavailable),"external filters disabled")!=NULL);
    REQUIRE(archive_read_free(unavailable)==ARCHIVE_OK);
    REQUIRE(argc==3);
    /* Un fichier de test original, explicitement fourni par l'appelant, lecture seule. */
    struct archive *reader=archive_read_new();
    REQUIRE(reader!=NULL);
    REQUIRE(archive_read_support_format_tar(reader)==ARCHIVE_OK);
    REQUIRE(archive_read_support_filter_gzip(reader)==ARCHIVE_OK);
    REQUIRE(archive_read_open_filename(reader,argv[1],10240)==ARCHIVE_OK);
    REQUIRE(archive_filter_code(reader,0)==ARCHIVE_FILTER_GZIP);
    REQUIRE(verify(reader)==0);
    puts("PASS archive tar.gz indépendante, fichier explicite, lecture seule");
    /* XAR synthétique : TOC XML compressée, SHA256 et données ordinaires. */
    reader=archive_read_new();
    REQUIRE(reader!=NULL);
    REQUIRE(archive_read_support_format_xar(reader)==ARCHIVE_OK);
    REQUIRE(archive_read_support_filter_none(reader)==ARCHIVE_OK);
    REQUIRE(archive_read_open_filename(reader,argv[2],10240)==ARCHIVE_OK);
    REQUIRE(verify(reader)==0);
    puts("PASS XAR indépendante, TOC XML et SHA256, fichier explicite");
    return 0;
}
