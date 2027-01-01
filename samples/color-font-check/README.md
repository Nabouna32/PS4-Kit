# 🎨 Sonde de couleurs OpenType

> Version : 1.0 | Dernière mise à jour : 2027-01-01 22:43 (Europe/Paris)

## 📌 Résumé

Témoin C du fournisseur HarfBuzz raster 15.2.0 : formation des séquences puis rendu COLRv1 et CBDT/CBLC en BGRA prémultiplié à 48 pixels. Il lit exclusivement les deux polices de test fournies, ne modifie aucun fichier, ne crée aucune texture GLES et ne change aucun état système.

## 📚 Sources des polices de référence

[Android 13 external/noto-fonts](https://android.googlesource.com/platform/external/noto-fonts/+/d86cd8bee313de19882772e944524abe089b6389/emoji-compat/) : Android.bp (blob afc0bfca0bd1b393036b0f6fd05d62eca2dfb3c4) installe le fichier Compat sous NotoColorEmoji.ttf et le fichier Flags sous NotoColorEmojiFlags.ttf. Le [fonts.xml](https://android.googlesource.com/platform/frameworks/base/+/0d3ff311e6e80dee7fe88a2a2cfa272ce231c3c6/data/fonts/fonts.xml) les utilise pour und-Zsye. La variante Legacy est ignorée dans ce profil. Aucun fichier Sony, aucun téléchargement automatique, aucune police intégrée au Kit.

| Fichier source | Blob Git | Octets |
|---|---|---:|
| font/NotoColorEmojiCompat.ttf (COLR/CPAL) | 3fc780f0ca97b2c70ed31e42a42ff2148d2997a8 | 2 961 984 |
| font/NotoColorEmojiFlags.ttf (CBDT/CBLC) | b5120cdd19e16264f2faa51a4b7bf5114ebb73d9 | 849 060 |

SHA-256 Compat bfaff6fc07bc99cb173c18c56e427254dca9b04915c600f2b851e4aa8d331b37 ; Flags a20c15a60b7761b8241ee5fe2b7538acca06198b9c5e2333ce87912f32183dd2. Conserver les deux notices amont LICENSE_OFL (SIL OFL 1.1, SHA-256 6a73f9541c2de74158c0e7cf6b0a58ef774f5a780bf191f2d7ec9cc53efe2bf2) et LICENSE_UNICODE (Unicode, SHA-256 431c7795a3ab8eaaf4b7a4bd493e1defb6aebc73b961ac2d6af758d27908142e) avec toute redistribution des fichiers.

## 🧪 Vérifications

| Témoin | Glyphe formé | Taille | Pixels colorés / alpha non nul |
|---|---:|---|---:|
| 🎬 U+1F3AC | 241 | 52×55 | 0 / 2263 |
| 😀 U+1F600 | 1696 | 53×51 | 2058 / 2109 |
| 🚀 U+1F680 | 1891 | 56×55 | 1406 / 1482 |
| 👩‍💻 séquence ZWJ | 1124 | 54×55 | 2300 / 2745 |
| 🇫🇷 deux indicateurs régionaux | 103 | 60×58 | 1547 / 2188 |

La claquette est volontairement grise dans cette police officielle : 141 niveaux opaques mesurés. Vérifier l'alpha partiel, prémultiplication RGB ≤ A, stride, taille, avance positive, indice de glyphe non nul et présence du vrai graphe COLRv1 / blob PNG CBDT ; pas de recoloration ni de fausse silhouette. Les séquences ci-dessus produisent un seul glyphe chacune, sans prétention à couvrir toutes les séquences Unicode.

- 🟢 Hôte : HarfBuzz et raster statiques 15.2.0 de la paire hôte conservée, branche de test explicitement liée aux bibliothèques Linux système (FreeType 2.14.2, PNG 1.6.57, zlib 1.3.1), UBSan sur le témoin. Les cinq lignes PASS, code 0 ; sans argument code 2, police absente et inversion des deux formats code 1. Ce témoin explore HarfBuzz OT/raster, **pas** une requalification de la fermeture hôte exacte du Kit (archives hôte PNG/Brotli retirées).
- 🟢 Compilation/liaison Orbis avec la fermeture exacte active FreeType 2.15.0 / HarfBuzz 15.2.0 / PNG 1.6.59, SDK c38eced, manifeste 7e49df6d3ae4173b267dd5e7c245560558addd13aae160adfe0fabc14c7543f5. BUILD_ID f754fb6d35a2f7d4 : Debug 48 107 600 octets, SHA-256 f1b195444fe19d8ce1fa6d04ad21e1e9d552efc093cd91fd806134a447c5685c ; Release 4 163 368 octets, SHA-256 6405e64e26a95fca19845617ed20508ffd6d3dab9809e5fe8d5e7ae4f5880440. hb_shape, hb_raster_paint_glyph, hb_ot_color_glyph_has_paint et hb_ot_color_glyph_reference_png définis dans l'ELF ; archive active dans Ninja.
- ⚪ Exécution PS4 réelle non réalisée ; aucune promesse de fidélité visuelle, aucun PKG créé.

## 🛠️ Compiler et exécuter

Utiliser la paire riche finale et ses dépendances exactes, voir [le fournisseur](../../docs/fournisseurs.md#-paire-finale-riche-freetype-2150--harfbuzz-1520). Pour CMake sur Orbis, transmettre le toolchain SDK et BUILD_ID (préfixe SHA-256 de main.c, CMakeLists.txt et manifeste SDK concaténés), CMAKE_BUILD_TYPE=Debug ou Release, FREETYPE_PREFIX, FREETYPE_FEATURE_PROFILE=rich-final, FREETYPE_HARFBUZZ_ROOT, FREETYPE_ZLIB_ROOT, FREETYPE_BZIP2_ROOT, FREETYPE_PNG_ROOT, FREETYPE_BROTLI_ROOT. Les chemins doivent viser les préfixes actifs du même mode. Le CMake natif de la paire vérifie les dépendances ; pas de pkg-config système sur cible.

Sur PC, exécuter color-font-check COLOR_TTF FLAGS_TTF après liaison avec HarfBuzz raster 15.2.0 et sa fermeture hôte documentée. Pour une future session matérielle explicitement autorisée, ajouter ces deux polices exactes et notices au répertoire assets de l'application de contrôle, vérifier leurs empreintes au préalable, puis installer un candidat Debug *sans changement de privilèges*. Armer klog avant lancement ; attendre COLOR-FONT BEGIN, cinq lignes PASS, END PASS, code 0. En cas d'échec, conserver le log et ne pas répéter en boucle. Aucun service réseau, accès hors des fichiers fournis ni modification du système.
