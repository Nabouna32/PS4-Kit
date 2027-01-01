# 🖼️ Pixels, images et glyphes

> Version : 1.16 | Dernière mise à jour : 2027-01-01 23:27 (Europe/Paris)

## 📌 Résumé

Le SDK fournit `<ps4-kit/pixels.h>` pour convertir et redimensionner des pixels décodés en mémoire, sans allocation. Des recettes statiques facultatives permettent aussi de compiler SDL2_image, WebP et FreeType pour Orbis, sans remplacer le SDK. Leurs intégrations, versions verrouillées et preuves sont détaillées dans le [guide SDK](sdk-llvm22.md). Le décodage et le rendu sur console ne sont pas encore validés.

## 🎮 Préparer un plan d’upload GLES (#905)

Le nouvel en-tête MIT [plane_upload.h](../runtime/ps4-kit/plane_upload.h) vérifie séparément l’arithmétique des dimensions, du stride signé, des textures paddées et du nombre d’octets. Il détermine si la source est contiguë, peut être utilisée avec GL_UNPACK_ROW_LENGTH, ou doit être repaquetée. Le stride négatif reste valide, mais exige une copie dans le bon ordre ; aucun appel GL ou accès à un tampon non fourni. La capacité effective reste à vérifier par le consommateur via son contrat mémoire. La fonction optionnelle `ps4_kit_plane_copy_rows` reçoit le début et la capacité réelle de l’allocation, l’offset de la première ligne visible, le stride signé, la longueur de ligne et la capacité destination. Elle copie uniquement les pixels visibles dans l’ordre logique, sans padding ni allocation. Troncature, underflow, recouvrement (padding compris) et dépassement sont refusés avant toute écriture ; ASan/UBSan C/C++ et quatre liaisons Orbis D/R qualifiés. Les clients doivent fournir des capacités réelles, pas déduites d’une allocation inconnue. La validation ne constitue pas un confinement ni une preuve de performance.

🟢 Tests hôte C/C++ ASan/UBSan, limites et plan inchangé sur refus, 316 932 comparaisons exactes avec le helper Kodi actuel (toutes les décisions et tous les champs), quatre liens Orbis D/R C/C++ réussis. L’alignement d’un pixel RGB paddé à quatre octets reste explicite.

🟢 En-tête exporté par le Kit et consommé par Kodi (OrbisPlaneUpload.h) et VLC (outputs.hpp). Les nouveaux scénarios de rendu restent à qualifier sur console.

### ↕️ Copier deux surfaces stridées (#1029)

`ps4_kit_plane_copy_rows_strided` étend le contrat compact existant à deux allocations indépendantes : adresse de base, capacité, offset de la première ligne logique et pas signé `ptrdiff_t` de chaque côté, nombre de lignes et octets visibles. Le cas d'usage VLC est un glyphe BGRA prémultiplié HarfBuzz bottom-up à recopier dans une cellule top-down avec stride de l'atlas et bord transparent ; les octets gardent leur ordre et leur alpha, aucune allocation ou copie intermédiaire, aucun remplissage lu ni écrasé.

Exemple : source inversée, destination à pas positif (dimensions, capacité et produits vérifiés au préalable par l'appelant).

```c
ps4_kit_plane_copy_rows_strided(destination, destination_bytes,
    destination_offset, destination_stride,
    source, source_bytes, source_last_row, -source_stride,
    visible_row_bytes, height);
```

Les deux spans sont vérifiés avant tout accès : premier/dernier rang, capacité réelle et dépassement, `PTRDIFF_MIN` sans overflow, pas plus petit que la ligne, chevauchement même uniquement dans le remplissage intermédiaire. Retour 1 si succès, 0 sans écriture sinon. L'ancien `ps4_kit_plane_copy_rows` conserve sa signature et son comportement compact en déléguant à ce même contrat. Le helper n'infère jamais la taille d'un buffer et ne valide pas les droits mémoire de l'appelant.

- 🟢 Hôte GCC/G++ ASan/UBSan : 5 376 dispositions stridées et 672 compactes, signes/offsets indépendants, comparaison de tous les octets y compris le remplissage, truncations, recouvrement, valeurs extrêmes et adresse débordante refusés. Les anciens témoins et la portée GLES passent aussi.
- 🟢 Liens natifs Orbis C11/C++20 Debug/Release, en-tête de la branche SHA-256 4889d63c2c55c96a7df808e11a19c0d8a5ce9a0664fd741eb4613ebd45339793 sur SDK a432989 : Debug C e0c30845a8e84a9e5a4378871e185b31dd9dba826f3cdbf41eaf254be7e6d167, C++ 2131a0fd5db079497e2164ca56097d2b6e498839f05ca865457e7a559e9ce213 ; Release C 93225b64181353e41db967096ff8f88f2a6d20412ab59a24c891fdf75dcc5359, C++ 0e81234f7d34aa7e50c634595f620326d2d3d07c8973c01bb15756061c1592e4.
- 🟢 Consommé dans VLC Orbis (#228), avec l'export 2b0604a : 3 678 cellules BGRA entières identiques bit à bit à l'ancienne copie, 3 833 séquences, capture GLES des emoji et du bouton Lecture/Pause identique aux preuves précédentes. Suite hôte complète, lien Orbis et CI verts ; seule l'API partagée est utilisée, aucun buffer intermédiaire. ⚪ Exécution console restant à confirmer.

### 🔧 Restaurer l’état GL de l’upload (#993)

En C++, <ps4-kit/plane_upload.h> fournit aussi ps4kit::GlesUnpackScope, utilisable autour de glTexImage2D ou glTexSubImage2D. Le consommateur donne les fonctions GL ordinaires et indique explicitement si GLES 3 ou EXT_unpack_subimage est disponible. La portée sauvegarde l’alignement et, si pris en charge, la longueur de ligne puis les rétablit à la destruction ; set permet de passer aux bords compacts sans interroger à nouveau le contexte. Les formats, données et appels de transfert restent du ressort de l’application.

- Aucun état modifié si l’alignement n’est pas 1, 2, 4 ou 8, si la longueur est négative ou si elle est non nulle sans support. La portée est non copiable ; une portée invalide doit être signalée au consommateur.
- Ne pas changer de contexte durant la portée ni modifier directement ces deux états (utiliser set ou une portée imbriquée). Les erreurs GL restent à traiter par le renderer ; le helper ne les efface pas et ne prétend pas vérifier le transfert.
- Les deux appels de lecture d’état peuvent coûter du temps : créer une portée par groupe d’uploads et réutiliser set, pas une par pixel ou ligne. GLES 2 sans extension ne lit que l’alignement.

Tests C/C++ hôte (ASan/UBSan) : état initial non nul, imbrication, sortie anticipée, GLES2 sans extension, valeurs invalides. Témoin de compilation avec les vraies déclarations GLES du SDK (Debug/Release), intégré à check SDK. Consommation par VLC et audit Kodi suivis dans #993 ; aucun résultat PS4 revendiqué.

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

## 🧪 Références historiques sur PC

Lancer `bash toolchain/test-images.sh` avec Clang (version du verrou SDK), pkg-config et les bibliothèques de développement. Versions pkg-config observées sous Ubuntu 26.04, libpng 1.6.57, libjpeg 2.1.5 et freetype2 26.5.20. Le premier argument permet de choisir une police locale. La référence DejaVu Sans vient de fonts-dejavu-core (licence Bitstream Vera et ajouts DejaVu, voir /usr/share/doc/fonts-dejavu-core/copyright). Aucun fichier tiers embarqué.

Le test génère un motif MIT de 64 × 64 pixels en mémoire. La limite de 4 096 pixels protège le tampon de sortie en gris, sans borner les allocations internes des bibliothèques.

| Voie | Mesure locale | Refus vérifié |
|---|---|---|
| PNG | 370 octets, restitution exacte | Flux tronqué, image 64 × 65 |
| JPEG qualité 95 | 1 582 octets, écart maximal 5/255, seuil 12 | En-tête tronqué, fin absente |
| FreeType à 32 px | é de 17 × 26 px | Police invalide, caractère absent |

Les deux avertissements JPEG de fin prématurée sont attendus. Les tailles dépendent du motif et des versions. Ce test facultatif demande des dépendances supplémentaires et reste séparé du contrôle de base.

## 🧩 Choisir une voie de décodage ou de rendu

| Besoin | Voie facultative | Preuve disponible |
|---|---|---|
| Charger PNG et JPEG | [SDL2_image](fournisseurs.md#-sdl2_image-facultatif) | Sondes C/C++ liées en Debug et Release ; exécution PS4 à vérifier |
| Charger un WebP | [WebP et SDL2_image](fournisseurs.md#webp-avec-le-fournisseur-kit) | Décodeur et démultiplexeur liés ; animation et formats avec perte non qualifiés |
| Charger TIFF | [TIFF et SDL2_image](fournisseurs.md#tiff-avec-le-fournisseur-kit) | Core reconstruit, D/R liés avec les fournisseurs actifs ; exécution PS4 ⚪ |
| Produire un glyphe | [FreeType portable](fournisseurs.md#-freetype-2150-facultatif) | Rendu sur PC et lien Orbis ; pas de preuve d’affichage console |

Ces voies ne constituent pas une qualification des interfaces natives `Sce*`. Les résultats matériels restent exclusivement dans la [grille de tests PS4](a-tester.md), avec le candidat réellement exécuté.

## ⚠️ Limites Orbis

Dans [l’audit C et C++ historique](evidence/orbis-capabilities.json), PngDec, PngEnc et JpegDec compilent. JpegEnc référençait `OrbisJpgEncOutputInfo`, un nom absent ; l’export corrige désormais uniquement cette faute vers le type `OrbisJpegEncOutputInfo` déjà déclaré dans `_types/jpeg.h` d’OpenOrbis 0.5.4. Le [témoin](../toolchain/test-orbis-jpeg-header.py) confirme l’échec d’origine, les identités exactes source/types/résultat et six compilations syntaxiques C/C++ (hôte, Debug, Release) avec SDK 0429b14. Aucun appel ni lien d’encodeur natif, aucune ABI inventée. Font et FontFt restent dépendants de `orbis/_types/font.h` absent. La compilation des en-têtes ne prouve ni liaison, ni droits de redistribution, ni fidélité sur console. Comparer les mêmes pixels après qualification des interfaces et des droits dans #225. La composition de texte complexe reste hors de cet essai.


## 🧩 libpng 1.6.59 statique

[Fournisseur générique](../toolchain/build-libpng.sh) facultatif, indépendant de SDL2_image et des interfaces Sce*. Source et avis verrouillés dans [libpng.lock.json](../toolchain/libpng.lock.json) (digest officiel de l'asset, signature non vérifiée). Licence PNG Reference Library v2 et notices MIT/MIT-0 conservées. Compilation statique avec optimisations SSE ordonnancées par la cible x86/LLVM du Kit (Jaguar btver2 sur Orbis), aucune bibliothèque zlib interne : imports inflate/deflate uniquement. Outils CLI, bibliothèques dynamiques et tests amont non construits dans ce profil.

```bash
# Cible : MODE=debug/release, ZLIB_PREFIX=$SDK.
# Hôte : MODE=host, ZLIB_PREFIX=préfixe hôte source exact.
zlib_args=()
if [ "$MODE" = host ]; then zlib_args+=("$ZLIB_PREFIX"); fi
./toolchain/build-libpng.sh "$MODE" "$SDK" "$LIBPNG_ARCHIVE" "$OUTPUT" "${zlib_args[@]}"
./toolchain/test-libpng.sh "$MODE" "$SDK" "$OUTPUT/prefix" "$CREATE_FSELF" "${zlib_args[@]}"
export PKG_CONFIG_PATH=
export PKG_CONFIG_LIBDIR="$OUTPUT/prefix/lib/pkgconfig:$ZLIB_PREFIX/lib/pkgconfig"
pkg-config --static --cflags --libs libpng
```

Le préfixe fournit une seule archive libpng16.a (normalisation du nom amont Generic), headers sous include/libpng16, aliases PC libpng/libpng16, CMake PNG::PNG, notices, source et manifeste. Fixer la fermeture zlib explicitement :

```cmake
set(PNG_ZLIB_LIBRARY "/chemin/libz.a")
set(PNG_ZLIB_HEADER_DIR "/chemin/include")
find_package(PNG 1.6.59 EXACT CONFIG REQUIRED PATHS "${PNG_PREFIX}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(application PRIVATE PNG::PNG)
```

Version/empreintes archive/zlib.h/zconf.h exactes comparées par CMake ; aucun choix hôte implicite. Ne pas mélanger deux versions libpng/zlib dans une même application.

### 🧪 Qualification

Hôte C/C++/CMake 3/3 : image RGBA originale 17×11, écriture/lecture mémoire, PNG 157 octets, pixels/alpha identiques, CRC b160dc92. D/R six OELF puis six depuis préfixes relocalisés, liens libpng16/libz exacts. Deux profils 14 fichiers ; manifestes D 4506912398f1687b6c0e3aff1eec8ae91289f8723171e5b4c6f1d38294464ac1 et R 0f76f62bf275b1a1396d43c0c5f59d0f4a11289235661081d1594180c0837982. Pas de test PS4 réel, pas d'entrée adversariale ; profil typographique riche #389 à construire séparément, aucune mutation ancien SDK.


## 🔎 Inventaire des imports natifs (#1013)

[Outil d'audit](../toolchain/audit-image-font-imports.py) · [preuve exacte SDK 8ca0636](evidence/image-font-imports.json), manifeste e72575d8db49a4817f4416d103337da6924d77f5e841feeacc15e2402573db92. Les bibliothèques d'import sont celles du SDK local (pas de module système copié). Les témoins C/C++ Debug/Release ne font que prendre l'adresse des symboles existants et ne sont jamais exécutés.

| Module | Imports | Déclarés | Syntaxe / lien |
|---|---:|---:|---|
| Font | 133 | 121 | 🔴 _types/font.h absent ; 121 listes de paramètres vides |
| FontFt | 16 | 2 | 🔴 même en-tête absent ; deux listes vides |
| PngDec | 6 | 5 | 🟢 4 liens ; DecodeWithInputControl non déclaré |
| PngEnc | 4 | 4 | 🟢 4 liens |
| JpegDec | 6 | 5 | 🟢 4 liens ; DecodeWithInputControl non déclaré |
| JpegEnc | 4 | 4 | 🟢 4 liens |

Les quatre headers images ont 18 noms déclarés, tous liés dans les quatre modes C/C++ D/R (16 ELF). Aucun des 169 noms d'import recensés pour les polices et images n'atteste à lui seul la signature, les champs ou le comportement. Les listes intégrales sont dans la preuve JSON ; ne pas créer un prototype à partir du seul nom.

### 🧭 Points d'ABI à vérifier

- Font/FontFt : l'en-tête _types/font.h manque toujours et 26 noms d'import n'apparaissent dans aucun des deux headers correspondants ; voir #974. Les 123 listes vides ne sont pas un contrat d'appel.
- PNG/JPEG : les déclarations OpenOrbis de fonctions QueryMemorySize reprennent notamment plusieurs paramètres de Create. Les en-têtes indépendants [PNG decode](https://github.com/shadps4-emu/shadPS4/blob/main/src/core/libraries/libpng/pngdec.h) (blob 81887cee0743669400a9eb98382f633cc8edc007), [PNG encode](https://github.com/shadps4-emu/shadPS4/blob/main/src/core/libraries/libpng/pngenc.h) (405f73ccfea145db2afa688023d4876d61a5794e) et [JPEG encode](https://github.com/shadps4-emu/shadPS4/blob/main/src/core/libraries/jpeg/jpegenc.h) (7bbad23671c9ef952f14237667149c5c5904d636) proposent un seul paramètre et un résultat entier signé. Ce sont des indices d'une implémentation secondaire GPL, non une preuve PS4 : aucune copie de code, aucune modification de signature ni appel réel effectué.
- Préparer la future sonde de décodage/encodage à partir de pixels synthétiques et d'un contrat indépendant confirmé (structure, dimensions, format, mémoire de travail, valeurs de retour). Ne jamais exécuter une fonction déclarée à partir d'une simple intuition. Le témoin ci-dessus ne teste ni lecture de glyphes système ni rendu.

⚪ Qualification PS4 réelle distincte dans #225/#974.


### 🧪 Sonde ciblée de demande de taille PNG (#1015)

Les sources PS4Recomp [PNG](https://github.com/wie-project/PS4Recomp/blob/main/pkg/runtime/modules/libScePngDec/ps4_pngdec.c) (blob eb283b19bd2b89a1aec002354b20c317b2837592) et [JPEG](https://github.com/wie-project/PS4Recomp/blob/main/pkg/runtime/modules/libSceJpegEnc/ps4_jpegenc.c) (70b48a11878a699302db22f2ba676ad8e92e3b7c) déclarent explicitement être des ports de shadPS4. Ce ne sont pas des confirmations indépendantes des trois signatures douteuses ; elles restent inchangées.

La quatrième, PngEncQueryMemorySize, est déjà déclarée avec un seul paramètre dans OpenOrbis, de façon cohérente avec ces références. La [sonde PNG](../samples/png-query-check/) utilise uniquement ce contrat existant : structure 16 octets, une largeur de 16, attribut et quatrième champ à zéro, un seul appel, retour brut et intégrité des champs. Aucun tampon alloué ni encodage. Hôte et liens Debug/Release vérifiés ; la procédure matérielle utilise exclusivement Debug pour klog. Pas de PKG ni console. Ne pas utiliser cette preuve pour les trois autres fonctions.

## 🎨 Coloration OpenType standard

La [sonde HarfBuzz raster COLRv1/CBDT (#1027)](../samples/color-font-check/) forme et rasterise les glyphes AOSP exacts, dont séquence ZWJ et drapeau. Hôte : cinq témoins, BGRA prémultiplié et transparence vérifiés ; liens Orbis D/R avec la paire active. Aucune police ajoutée au SDK, aucune exécution PS4 ni rendu GLES revendiqués. Le détail des sources, licences, résultats et procédure est dans la sonde.
