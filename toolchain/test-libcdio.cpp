/* SPDX-License-Identifier: MIT */
#include <cdio++/iso9660.hpp>
#include <cdio/util.h>
#include <cstring>
#include <cstdio>
#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
int main(int argc,char **argv)
{
    REQUIRE(argc==2);
    ISO9660::IFS image;
    REQUIRE(image.open(argv[1],ISO_EXTENSION_ROCK_RIDGE));
    char *volume=nullptr;
    REQUIRE(image.get_volume_id(volume));
    REQUIRE(volume && std::strcmp(volume,"KITISO")==0);
    cdio_free(volume);
    ISO9660::Stat *info=image.stat("/NESTED/README.TXT",true);
    static const char original[]="PS4 Kit original ISO witness\n";
    REQUIRE(info && info->p_stat && info->p_stat->total_size==std::strlen(original));
    char block[ISO_BLOCKSIZE]={0};
    REQUIRE(image.seek_read(block,info->p_stat->lsn,1)==ISO_BLOCKSIZE);
    REQUIRE(!std::memcmp(block,original,std::strlen(original)));
    delete info;
    std::puts("PASS libiso9660++ image explicite et octets exacts");
    return 0;
}
