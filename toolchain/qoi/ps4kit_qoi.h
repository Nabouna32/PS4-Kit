/* SPDX-License-Identifier: MIT */
#pragma once
#include <stddef.h>
#include "qoi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PS4_KIT_QOI_OK = 0,
    PS4_KIT_QOI_INVALID_ARGUMENT,
    PS4_KIT_QOI_INVALID_FORMAT,
    PS4_KIT_QOI_BUDGET_EXCEEDED,
    PS4_KIT_QOI_DECODE_FAILED
} Ps4KitQoiStatus;

typedef struct {
    Ps4KitQoiStatus status;
    qoi_desc desc;
    void *pixels;
    size_t decoded_bytes;
} Ps4KitQoiImage;

/* Lecture mémoire stricte : le budget porte sur les octets pixels décodés,
 * pas sur le RSS, le tampon source ou le coût de l'allocateur.
 * channels: 0 (source), 3 (RGB) ou 4 (RGBA). Échec : pixels NULL.
 * Une image réussie appartient à l'appelant, qui appelle release une fois. */
Ps4KitQoiImage ps4_kit_qoi_decode(const void *data, size_t size, int channels,
                                size_t max_decoded_bytes);
void ps4_kit_qoi_release(Ps4KitQoiImage *image);

#ifdef __cplusplus
}
#endif
