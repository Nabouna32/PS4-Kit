// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#ifdef __ORBIS__
#ifdef __cplusplus
extern "C"
#endif
int __wrap_fstatvfs(int, struct statvfs *);
#endif

typedef struct {
    uint64_t device, total_bytes, available_bytes;
} Ps4KitVolume;

// Renvoie zéro ou un errno positif. La sortie reste intacte en cas d’erreur.
static inline int ps4_kit_volume_capacity(Ps4KitVolume *out, uint64_t device,
                                         uint64_t unit, uint64_t blocks, uint64_t available)
{
    if (!out || device == UINT64_MAX || !unit || !blocks || available > blocks) return EINVAL;
    if (blocks > UINT64_MAX / unit || unit * available == UINT64_MAX) return EOVERFLOW;
    Ps4KitVolume value = {device, unit * blocks, unit * available};
    *out = value;
    return 0;
}

// Chemin de répertoire fourni par l’application. Ne pas suivre un lien final.
// L’ouverture atteste seulement l’accès au répertoire à cet instant.
static inline int ps4_kit_volume_probe(const char *path, Ps4KitVolume *out)
{
    if (!path || path[0] != '/' || !out) return EINVAL;
    errno = 0;
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_DIRECTORY | O_NOFOLLOW, 0);
    if (fd < 0) return errno ? errno : EIO;
    struct stat identity;
    struct statvfs space;
    memset(&identity, 0, sizeof(identity));
    identity.st_dev = (dev_t)-1;
    memset(&space, 0, sizeof(space));
    // Une capacité disponible de zéro est légitime (volume plein). Ne pas
    // la fabriquer en cas de champ omis par un fournisseur.
    space.f_bavail = (fsblkcnt_t)-1;
    Ps4KitVolume result;
    int error = 0;
    errno = 0;
    if (fstat(fd, &identity) != 0) error = errno ? errno : EIO;
    else if (identity.st_mode == 0 || identity.st_dev == (dev_t)-1) error = EIO;
    else if (!S_ISDIR(identity.st_mode)) error = ENOTDIR;
#ifdef __ORBIS__
    else if ((errno = 0, __wrap_fstatvfs(fd, &space)) != 0) error = errno ? errno : EIO;
#else
    else if ((errno = 0, fstatvfs(fd, &space)) != 0) error = errno ? errno : EIO;
#endif
    else if (space.f_bavail == (fsblkcnt_t)-1) error = EIO;
    else error = ps4_kit_volume_capacity(&result, (uint64_t)identity.st_dev, space.f_frsize,
                                          space.f_blocks, space.f_bavail);
    errno = 0;
    if (close(fd) != 0 && !error) error = errno ? errno : EIO;
    if (!error) *out = result;
    return error;
}

typedef int (*Ps4KitVolumeProbe)(const char *, Ps4KitVolume *);
typedef struct {
    const char *path;
    Ps4KitVolume volume;
} Ps4KitMount;

// Écrire dans un tampon de travail distinct du dernier relevé confirmé.
// Aucun résultat partiel ne doit être publié, même en cas de retrait en cours.
static inline int ps4_kit_scan_volumes(uint64_t parent_device, const char *const *paths,
                                       size_t slots, Ps4KitVolumeProbe probe,
                                       Ps4KitMount *scratch, size_t capacity, size_t *count)
{
    if (!count) return EINVAL;
    *count = 0;
    if (parent_device == UINT64_MAX || !paths || !slots || !probe || !scratch) return EINVAL;
    size_t found = 0;
    for (size_t i = 0; i < slots; ++i) {
        if (!paths[i] || paths[i][0] != '/') return EINVAL;
        Ps4KitVolume volume = {UINT64_MAX, 0, UINT64_MAX};
        int error = probe(paths[i], &volume);
        if (error == ENOENT || error == ENOTDIR) continue;
        if (error) return error;
        if (volume.device == UINT64_MAX || !volume.total_bytes ||
            volume.available_bytes == UINT64_MAX || volume.available_bytes > volume.total_bytes)
            return EIO;
        if (volume.device == parent_device) continue;
        if (found == capacity) return ENOBUFS;
        scratch[found].path = paths[i];
        scratch[found++].volume = volume;
    }
    *count = found;
    return 0;
}

// Observer un chemin à la fois, sans dépendre de fstatvfs.
// Une identité identique à celle du parent ne prouve pas une absence.
typedef enum {
    PS4_KIT_SLOT_UNKNOWN, PS4_KIT_SLOT_ABSENT, PS4_KIT_SLOT_PRESENT
} Ps4KitSlotState;

typedef struct {
    Ps4KitSlotState state;
    int error;
    uint64_t device;
} Ps4KitSlot;

static inline int ps4_kit_directory_device(const char *path, uint64_t *device)
{
    if (!path || path[0] != '/' || !device) return EINVAL;
    errno = 0;
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_DIRECTORY | O_NOFOLLOW, 0);
    if (fd < 0) return errno ? errno : EIO;
    struct stat identity;
    memset(&identity, 0, sizeof(identity));
    identity.st_dev = (dev_t)-1;
    int error = 0;
    errno = 0;
    if (fstat(fd, &identity) != 0) error = errno ? errno : EIO;
    else if (identity.st_mode == 0 || identity.st_dev == (dev_t)-1) error = EIO;
    else if (!S_ISDIR(identity.st_mode)) error = ENOTDIR;
    errno = 0;
    if (close(fd) != 0 && !error) error = errno ? errno : EIO;
    if (!error) *device = (uint64_t)identity.st_dev;
    return error;
}

typedef int (*Ps4KitDeviceProbe)(const char *, uint64_t *);

static inline Ps4KitSlot ps4_kit_volume_slot(const char *parent, const char *path,
                                             Ps4KitDeviceProbe probe)
{
    Ps4KitSlot result = {PS4_KIT_SLOT_UNKNOWN, EINVAL, 0};
    if (!parent || parent[0] != '/' || !path || path[0] != '/' || !probe) return result;
    uint64_t base = UINT64_MAX, child = UINT64_MAX;
    result.error = probe(parent, &base);
    if (result.error) return result;
    if (base == UINT64_MAX) { result.error = EIO; return result; }
    result.error = probe(path, &child);
    if (result.error == ENOENT) result.state = PS4_KIT_SLOT_ABSENT;
    if (!result.error && child == UINT64_MAX) result.error = EIO;
    if (!result.error) {
        result.device = child;
        if (child != base) result.state = PS4_KIT_SLOT_PRESENT;
    }
    return result;
}
