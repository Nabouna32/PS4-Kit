# 🖼️ Images et glyphes sur PC

> Version : 1.0 | Dernière mise à jour : 2026-12-21 10:50 (Europe/Paris)

## 📌 Résumé

Pour une miniature en gris, libpng préserve chaque niveau et libjpeg accepte une perte mesurable. FreeType rend un glyphe accentué. Ces résultats sur PC ne justifient aucun nouvel export Orbis.

## 🧪 Reproduction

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
