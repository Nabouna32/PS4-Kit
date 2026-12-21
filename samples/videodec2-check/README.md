# 🎞️ Videodec2 A04

> Version : 1.3 | Dernière mise à jour : 2026-12-21 02:41 (Europe/Paris)

La sonde KITV00164 teste le retour local d’un datagramme multicast puis crée et libère une file de calcul et un décodeur AVC Videodec2. Elle soumet une [IDR de référence](../../docs/avc-idr.md) et compare les deux plans NV12 sans affichage. Les deux verdicts sont indépendants.

## 🔧 Reproduction privée

Avec Python 3.14.4 et xxd 2025-11-26, depuis la racine, définir SDK (export LLVM 22 natif), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10) et placer create-fself dans le PATH. Utiliser une sortie neuve et un chemin sans espaces.

```bash
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a04
```

Empreintes SHA-256 utilisées pour A04

- Manifeste SDK `3b6061de85fd343f02344b97d2e74d11d15c4e9341111044dcba0f28485ecb5e`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.

## 🧪 Lecture

Installer uniquement PS4-Kit-VD2-A04.pkg et lancer PS4 Kit - Videodec2 A04 une fois. Le retour au menu est attendu. En cas d’erreur, relever le code sans relancer.

Lire le dernier bloc VD2A04 de `/data/ps4-kit/vd2-164.log`.

- `NET PASS` exige adhésion au groupe 239.255.0.42, envoi sur port éphémère, réception du contenu attendu, retrait et fermeture. Attente de 1,2 seconde maximum dans poll. Ce test local ne valide ni un pair distant ni DNS-SD.
- A04 exige les macros SDK corrigées 12/13 à la compilation Orbis. Aucune seconde paire codée en dur à l’exécution.
- Après BEGIN, attendre la création de la file et AVC_CREATE. La limite du décodeur reste fixée à 1280 × 720, profil High niveau 5.1. La seule image soumise est une IDR 320 × 240. DECODE puis au besoin un FLUSH avec une seconde surface. Les deux surfaces et le flux restent alloués jusqu’à AVC_DELETE.
- Le contrôle refuse une adresse étrangère, un format différent de zéro, une géométrie inattendue et un pas incompatible avec la capacité déclarée. NV12_PASS exige 115 200 octets visibles conformes en ignorant les marges. PIXEL_MISMATCH indique le premier indice divergent dans les plans compacts.
- END PASS exige aussi la restitution complète des ressources vidéo. Un refus réseau reste visible séparément. La sonde limite la file à 16 Mio, chaque zone du décodeur à 32 Mio et chaque surface à 8 Mio avant arrondi à 16 Kio. Si la propriété reste incertaine, le processus se termine sans libération manuelle du tampon encore utilisé.

Une image isolée ne qualifie ni la lecture continue ni la présentation GPU. Un journal absent ou incomplet reste indéterminé. Ne pas relancer après une erreur. A03 reste reproductible au commit df13558.
