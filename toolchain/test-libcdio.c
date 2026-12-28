/* SPDX-License-Identifier: MIT */
#include <cdio/cdio.h>
#include <cdio/iso9660.h>
#include <cdio/udf.h>
#include <cdio/udf_file.h>
#include <cdio/util.h>
#include <stdio.h>
#include <string.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
static int read_iso(const char *path, iso_extension_mask_t extension)
{
    static const char original[]="PS4 Kit original ISO witness\n";
    static const char unicode[]="Texte Unicode original\n";
    iso9660_t *iso=iso9660_open_ext(path,extension);
    REQUIRE(iso!=NULL);
    cdio_utf8_t *volume=NULL;
    REQUIRE(iso9660_ifs_get_volume_id(iso,&volume));
    REQUIRE(volume && strcmp(volume,"KITISO")==0);
    cdio_free(volume);
    iso9660_stat_t *info=iso9660_ifs_stat_translate(iso,"/NESTED/README.TXT");
    REQUIRE(info && info->total_size==strlen(original));
    char block[ISO_BLOCKSIZE]={0};
    REQUIRE(iso9660_iso_seek_read(iso,block,info->lsn,1)==ISO_BLOCKSIZE);
    REQUIRE(!memcmp(block,original,strlen(original)));
    iso9660_stat_free(info);
    info=iso9660_ifs_stat(iso,"/NESTED/Café.ordinaire.txt");
    REQUIRE(info && info->total_size==strlen(unicode));
    REQUIRE(iso9660_iso_seek_read(iso,block,info->lsn,1)==ISO_BLOCKSIZE);
    REQUIRE(!memcmp(block,unicode,strlen(unicode)));
    iso9660_stat_free(info);
    REQUIRE(iso9660_close(iso));
    return 0;
}
#ifdef CDIO_TEST_STAT_COPY
static int test_copy(const char *path)
{
    iso9660_t *iso=iso9660_open_ext(path,ISO_EXTENSION_ROCK_RIDGE);
    REQUIRE(iso);
    iso9660_stat_t *source=iso9660_ifs_stat(iso,"/NESTED/README.TXT");
    REQUIRE(source);
    iso9660_stat_t *copy=iso9660_stat_clone(source);
    REQUIRE(copy && copy!=source && !strcmp(copy->filename,source->filename) &&
            copy->total_size==source->total_size && copy->lsn==source->lsn);
    iso9660_stat_free(source);
    REQUIRE(!strcmp(copy->filename,"README.TXT") && copy->total_size==strlen("PS4 Kit original ISO witness\n"));
    iso9660_stat_free(copy);
    /* Le lien est une métadonnée de l'image, il n'est jamais suivi. */
    source=iso9660_ifs_stat(iso,"/NESTED/LINK.TXT");
    REQUIRE(source && source->rr.psz_symlink && !strcmp(source->rr.psz_symlink,"README.TXT"));
    copy=iso9660_stat_clone(source);
    REQUIRE(copy && copy!=source && copy->rr.psz_symlink!=source->rr.psz_symlink &&
            !strcmp(copy->rr.psz_symlink,source->rr.psz_symlink) &&
            copy->rr.i_symlink==source->rr.i_symlink &&
            copy->rr.i_symlink_max==source->rr.i_symlink_max &&
            copy->rr.st_mode==source->rr.st_mode);
    iso9660_stat_free(source);
    REQUIRE(!strcmp(copy->filename,"LINK.TXT") && !strcmp(copy->rr.psz_symlink,"README.TXT"));
    iso9660_stat_free(copy);
    REQUIRE(iso9660_close(iso));
    puts("PASS clone C : nom et symlink Rock Ridge indépendants");
    return 0;
}
#endif
int main(int argc,char **argv)
{
    REQUIRE(argc==2);
    REQUIRE(read_iso(argv[1],ISO_EXTENSION_ROCK_RIDGE)==0);
    REQUIRE(read_iso(argv[1],ISO_EXTENSION_JOLIET)==0);
#ifdef CDIO_TEST_STAT_COPY
    REQUIRE(test_copy(argv[1])==0);
#endif
    /* Le profil ne propose aucun média implicite/lecteur physique. */
    REQUIRE(cdio_get_default_device(NULL)==NULL);
    REQUIRE(cdio_get_devices(DRIVER_DEVICE)==NULL);
    REQUIRE(cdio_get_devices(DRIVER_UNKNOWN)==NULL);
    REQUIRE(cdio_open(NULL,DRIVER_UNKNOWN)==NULL);
    REQUIRE(cdio_open_cd(NULL)==NULL);
    udf_t *udf=udf_open(argv[1]);
    REQUIRE(udf);
    char id[128]={0};
    REQUIRE(udf_get_volume_id(udf,id,sizeof(id))>0 && strcmp(id,"KITISO")==0);
    udf_dirent_t *root=udf_get_root(udf,true,0);
    REQUIRE(root);
    udf_dirent_t *file=udf_fopen(root,"/NESTED/README.TXT");
    REQUIRE(file);
    const char original[]="PS4 Kit original ISO witness\n";
    char block[UDF_BLOCKSIZE]={0};
    REQUIRE(udf_get_file_length(file)==strlen(original));
    REQUIRE(udf_read_block(file,block,1)>=(ssize_t)strlen(original));
    REQUIRE(!memcmp(block,original,strlen(original)));
    REQUIRE(udf_dirent_free(file));
    REQUIRE(udf_dirent_free(root));
    REQUIRE(udf_close(udf));
    puts("PASS image originale ISO/Rock Ridge/Joliet/UDF, fichiers exacts, aucun lecteur");
    return 0;
}
