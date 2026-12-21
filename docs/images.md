# 🖼️ Pixels, images et glyphes

> Version : 1.1 | Dernière mise à jour : 2026-12-21 11:05 (Europe/Paris)

## 📌 Résumé

Le SDK fournit `<ps4-kit/pixels.h>` pour convertir et redimensionner des pixels décodés en mémoire, sans allocation. Les codecs et FreeType restent des références sur PC.

## 🎨 Créer une miniature

```c
#include <ps4-kit/pixels.h>

Ps4KitPixelResult thumbnail(const void *rgba, size_t in_bytes, void *bgra, size_t out_bytes)
{
    Ps4KitPixelLayout src = {640, 480, 2560, in_bytes, PS4_KIT_RGBA8};
    Ps4KitPixelLayout dst = {160, 120, 640, out_bytes, PS4_KIT_BGRA8};
    return ps4_kit_pixels_blit(rgba, src, bgra, dst);
}
```

Dimensions en pixels, pas et capacités en octets. Les capacités doivent décrire les vrais tampons. Le pas inclut le remplissage laissé intact. `ps4_kit_pixel_span` vérifie la disposition et renvoie la taille utile, sans remplissage final. Les zones utiles, espaces entre lignes compris, doivent être disjointes.

| Résultat | Signification |
|---|---|
| PS4_KIT_PIXELS_OK | Écriture terminée |
| PS4_KIT_PIXELS_INVALID | Pointeur nul, dimension nulle ou format inconnu |
| PS4_KIT_PIXELS_RANGE | Pas ou capacité insuffisants, débordement |
| PS4_KIT_PIXELS_OVERLAP | Zones superposées |

Les refus précèdent toute écriture. Ordre des octets GRAY8, RGB8, RGBA8 ou BGRA8 avec préfixe `PS4_KIT_`. Alpha droit conservé, ajouté à 255 ou supprimé sans composition. Gris calculé par (77R + 150G + 29B + 128) / 256 en division entière, sans correction gamma. Le voisin le plus proche du centre est retenu, en privilégiant la droite et le bas à égalité. Ce choix convient aux sprites et peut produire du crénelage en réduction.

`./ps4-kit check` vérifie les conversions en C et C++. Voir [les exemples exécutables](../toolchain/test-pixels.c).

## 🧪 Codecs et polices sur PC

Lancer `bash toolchain/test-images.sh` avec Clang 22, pkg-config et les bibliothèques de développement. Versions pkg-config observées sous Ubuntu 26.04, libpng 1.6.57, libjpeg 2.1.5 et freetype2 26.5.20. Le premier argument permet de choisir une police locale. La référence DejaVu Sans vient de fonts-dejavu-core (licence Bitstream Vera et ajouts DejaVu, voir /usr/share/doc/fonts-dejavu-core/copyright). Aucun fichier tiers embarqué.

Le test génère un motif MIT de 64 × 64 pixels en mémoire. La limite de 4 096 pixels protège le tampon de sortie en gris, sans borner les allocations internes des bibliothèques.

| Voie | Mesure locale | Refus vérifié |
|---|---|---|
| PNG | 370 octets, restitution exacte | Flux tronqué, image 64 × 65 |
| JPEG qualité 95 | 1 582 octets, écart maximal 5/255, seuil 12 | En-tête tronqué, fin absente |
| FreeType à 32 px | é de 17 × 26 px | Police invalide, caractère absent |

Les deux avertissements JPEG de fin prématurée sont attendus. Les tailles dépendent du motif et des versions. Ce test facultatif demande des dépendances supplémentaires et reste séparé du contrôle de base.

## ⚠️ Limites Orbis

Dans [l’audit C et C++](evidence/orbis-capabilities.json), PngDec, PngEnc et JpegDec compilent. JpegEnc référence OrbisJpgEncOutputInfo, type inconnu. Font et FontFt dépendent de orbis/_types/font.h absent. La compilation des en-têtes ne prouve ni liaison, ni droits de redistribution, ni fidélité sur console. Comparer les mêmes pixels après qualification des interfaces et des droits dans #225. La composition de texte complexe reste hors de cet essai.
