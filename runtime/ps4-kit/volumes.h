// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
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
    if (!out || !unit || !blocks || available > blocks) return EINVAL;
    if (blocks > UINT64_MAX / unit) return EOVERFLOW;
    Ps4KitVolume value = {device, unit * blocks, unit * available};
    *out = value;
    return 0;
}

// Chemin de répertoire fourni par l’application. Ne pas suivre un lien final.
// L’ouverture atteste seulement l’accès au répertoire à cet instant.
static inline int ps4_kit_volume_probe(const char *path, Ps4KitVolume *out)
{
    if (!path || path[0] != '/' || !out) return EINVAL;
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_DIRECTORY | O_NOFOLLOW, 0);
    if (fd < 0) return errno ? errno : EIO;
    struct stat identity;
    struct statvfs space;
    Ps4KitVolume result;
    int error = 0;
    if (fstat(fd, &identity) != 0) error = errno ? errno : EIO;
    else if (!S_ISDIR(identity.st_mode)) error = ENOTDIR;
#ifdef __ORBIS__
    else if (__wrap_fstatvfs(fd, &space) != 0) error = errno ? errno : EIO;
#else
    else if (fstatvfs(fd, &space) != 0) error = errno ? errno : EIO;
#endif
    else error = ps4_kit_volume_capacity(&result, (uint64_t)identity.st_dev, space.f_frsize,
                                          space.f_blocks, space.f_bavail);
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
    if (!paths || !slots || !probe || !scratch) return EINVAL;
    size_t found = 0;
    for (size_t i = 0; i < slots; ++i) {
        if (!paths[i] || paths[i][0] != '/') return EINVAL;
        Ps4KitVolume volume;
        int error = probe(paths[i], &volume);
        if (error == ENOENT || error == ENOTDIR) continue;
        if (error) return error;
        if (volume.device == parent_device) continue;
        if (found == capacity) return ENOBUFS;
        scratch[found].path = paths[i];
        scratch[found++].volume = volume;
    }
    *count = found;
    return 0;
}
