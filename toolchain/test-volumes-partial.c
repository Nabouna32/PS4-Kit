// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <assert.h>
#include <stdio.h>

// Les doubles ne touchent à aucun fichier réel. Contrat POSIX exact, avec
// fournisseurs défaillants qui omettent une sortie malgré un retour de succès.
enum Mode { GOOD, OPEN_FAIL, STAT_FAIL, MODE_MISSING, DEVICE_MISSING, NOT_DIRECTORY,
            SPACE_FAIL, UNIT_MISSING, BLOCKS_MISSING, AVAILABLE_MISSING,
            IMPOSSIBLE_AVAILABLE, CLOSE_FAIL, STAT_AND_CLOSE_FAIL };
static enum Mode mode;
static unsigned closed;
static int fake_open(const char *path, int flags, ...)
{
    assert(path && path[0]=='/' && (flags&O_DIRECTORY) && (flags&O_NOFOLLOW));
    if (mode==OPEN_FAIL) return -1;
    return 17;
}
static int fake_fstat(int fd, struct stat *out)
{
    assert(fd==17);
    if (mode==STAT_FAIL || mode==STAT_AND_CLOSE_FAIL) { errno=EACCES; return -1; }
    if (mode!=MODE_MISSING) out->st_mode=(mode==NOT_DIRECTORY?S_IFREG:S_IFDIR);
    if (mode!=DEVICE_MISSING) out->st_dev=0; // zero may be a genuine device identity
    return 0;
}
static int fake_fstatvfs(int fd, struct statvfs *out)
{
    assert(fd==17);
    if (mode==SPACE_FAIL) return -1;
    if (mode!=UNIT_MISSING) out->f_frsize=512;
    if (mode!=BLOCKS_MISSING) out->f_blocks=16;
    if (mode!=AVAILABLE_MISSING) out->f_bavail=(mode==IMPOSSIBLE_AVAILABLE?17:0);
    return 0;
}
static int fake_close(int fd)
{
    assert(fd==17); ++closed;
    if (mode==CLOSE_FAIL || mode==STAT_AND_CLOSE_FAIL) return -1;
    return 0;
}
#define open fake_open
#define fstat fake_fstat
#define fstatvfs fake_fstatvfs
#define close fake_close
#include <ps4-kit/volumes.h>
#undef open
#undef fstat
#undef fstatvfs
#undef close

static void failure(enum Mode m, int expected)
{
    mode=m; closed=0; errno=EPERM;
    Ps4KitVolume out={8,9,10};
    assert(ps4_kit_volume_probe("/test", &out)==expected);
    assert(out.device==8 && out.total_bytes==9 && out.available_bytes==10);
    assert(closed==(m==OPEN_FAIL?0u:1u));
}
static int missing_device(const char *path, uint64_t *out)
{
    if (path[1]=='p') *out=0;
    return 0;
}
static int incomplete_volume(const char *path, Ps4KitVolume *out)
{
    out->device=3; out->total_bytes=100;
    if (path[1]=='a') out->available_bytes=0;
    return 0;
}
static int invalid_volume(const char *path, Ps4KitVolume *out)
{
    (void)path; out->device=3; out->total_bytes=100; out->available_bytes=101;
    return 0;
}
int main(void)
{
    failure(OPEN_FAIL,EIO); failure(STAT_FAIL,EACCES); failure(MODE_MISSING,EIO);
    failure(DEVICE_MISSING,EIO); failure(NOT_DIRECTORY,ENOTDIR);
    failure(SPACE_FAIL,EIO); failure(UNIT_MISSING,EINVAL); failure(BLOCKS_MISSING,EINVAL);
    failure(AVAILABLE_MISSING,EIO); failure(IMPOSSIBLE_AVAILABLE,EINVAL);
    failure(CLOSE_FAIL,EIO); failure(STAT_AND_CLOSE_FAIL,EACCES);
    mode=GOOD; closed=0;
    Ps4KitVolume value={8,9,10};
    assert(!ps4_kit_volume_probe("/test",&value) && value.device==0 &&
           value.total_bytes==8192 && value.available_bytes==0 && closed==1);
    uint64_t d=15;
    mode=DEVICE_MISSING; assert(ps4_kit_directory_device("/test",&d)==EIO && d==15);
    mode=GOOD; assert(!ps4_kit_directory_device("/test",&d) && d==0);
    Ps4KitSlot slot=ps4_kit_volume_slot("/parent","/child",missing_device);
    assert(slot.state==PS4_KIT_SLOT_UNKNOWN && slot.error==EIO);
    slot=ps4_kit_volume_slot("/missing","/child",missing_device);
    assert(slot.state==PS4_KIT_SLOT_UNKNOWN && slot.error==EIO);
    const char *paths[]={"/a","/b"};
    Ps4KitMount scratch[2]; size_t count=4;
    assert(ps4_kit_scan_volumes(0,paths,2,incomplete_volume,scratch,2,&count)==EIO && count==0);
    assert(ps4_kit_scan_volumes(0,paths,1,incomplete_volume,scratch,2,&count)==0 && count==1);
    assert(scratch[0].volume.available_bytes==0);
    assert(ps4_kit_scan_volumes(0,paths,1,invalid_volume,scratch,2,&count)==EIO && count==0);
    assert(ps4_kit_scan_volumes(UINT64_MAX,paths,1,incomplete_volume,scratch,2,&count)==EINVAL && count==0);
    assert(ps4_kit_volume_capacity(&value,UINT64_MAX,1,10,5)==EINVAL);
    assert(ps4_kit_volume_capacity(&value,0,1,UINT64_MAX,UINT64_MAX)==EOVERFLOW);
    puts("PASS missing identity/capacity, zero device/full volume, close and callback failures");
    return 0;
}
