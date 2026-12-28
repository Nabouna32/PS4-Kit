/* SPDX-License-Identifier: MIT */
#include <cdio++/iso9660.hpp>
#include <cdio/util.h>
#include <cstring>
#include <cstdio>
#include <memory>
#include <utility>
#include <type_traits>
#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
#ifdef CDIO_TEST_STAT_COPY
static int test_copy(ISO9660::IFS& image)
{
    static_assert(std::is_nothrow_move_constructible_v<ISO9660::Stat>);
    static_assert(std::is_nothrow_move_assignable_v<ISO9660::Stat>);
    auto source=std::unique_ptr<ISO9660::Stat>(image.stat("/NESTED/LINK.TXT",false));
    REQUIRE(source && source->p_stat && source->p_stat->rr.psz_symlink);
    ISO9660::Stat copied(*source), assigned(nullptr);
    REQUIRE(&(assigned=*source)==&assigned);
    REQUIRE(copied.p_stat!=source->p_stat && assigned.p_stat!=source->p_stat &&
            copied.p_stat!=assigned.p_stat);
    REQUIRE(copied.p_stat->rr.psz_symlink!=source->p_stat->rr.psz_symlink &&
            assigned.p_stat->rr.psz_symlink!=source->p_stat->rr.psz_symlink &&
            copied.p_stat->rr.psz_symlink!=assigned.p_stat->rr.psz_symlink);
    source.reset();
    REQUIRE(!std::strcmp(copied.p_stat->filename,"LINK.TXT") &&
            !std::strcmp(copied.p_stat->rr.psz_symlink,"README.TXT") &&
            !std::strcmp(assigned.p_stat->rr.psz_symlink,"README.TXT"));
    auto& alias=copied;
    auto* before=copied.p_stat;
    REQUIRE(&(copied=alias)==&copied && copied.p_stat==before);
    ISO9660::Stat moved(std::move(copied));
    REQUIRE(!copied.p_stat && moved.p_stat==before);
    ISO9660::Stat moved_again(nullptr);
    moved_again=std::move(moved);
    REQUIRE(!moved.p_stat && moved_again.p_stat==before);
    auto& move_alias=moved_again;
    moved_again=std::move(move_alias);
    REQUIRE(moved_again.p_stat==before && !std::strcmp(moved_again.p_stat->rr.psz_symlink,"README.TXT"));
    // Affectation sur un propriétaire déjà alimenté : l'ancien contenu est libéré.
    assigned=moved_again;
    REQUIRE(assigned.p_stat!=moved_again.p_stat &&
            assigned.p_stat->rr.psz_symlink!=moved_again.p_stat->rr.psz_symlink);
    assigned=std::move(moved_again);
    REQUIRE(!moved_again.p_stat && assigned.p_stat==before);
    ISO9660::Stat empty(copied);
    REQUIRE(!empty.p_stat);
    empty=assigned;
    REQUIRE(empty.p_stat && empty.p_stat!=assigned.p_stat);
    std::puts("PASS copie profonde C++, self-assignment et move Rock Ridge");
    return 0;
}
#endif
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
#ifdef CDIO_TEST_STAT_COPY
    REQUIRE(test_copy(image)==0);
#endif
    std::puts("PASS libiso9660++ image explicite et octets exacts");
    return 0;
}
