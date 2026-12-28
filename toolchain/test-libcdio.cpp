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
    ISO9660::PVD *pvd=image.read_pvd();
    REQUIRE(pvd && pvd->get_pvd_block_size()==ISO_BLOCKSIZE);
    delete pvd;
    // Liaison effective du wrapper CDIO et propagation normale d'une
    // opération non prise en charge : aucun accès à un lecteur.
    bool unsupported=false;
    try {
        possible_throw_device_exception(DRIVER_OP_UNSUPPORTED);
    } catch (DriverOpUnsupported &error) {
        unsupported=(error.get_code()==DRIVER_OP_UNSUPPORTED);
    }
    REQUIRE(unsupported);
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
