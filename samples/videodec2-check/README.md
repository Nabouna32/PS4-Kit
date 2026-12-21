# 🎞️ Videodec2 A05

> Version : 1.4 | Dernière mise à jour : 2026-12-21 02:51 (Europe/Paris)

La sonde KITV00168 mesure séparément les tailles de fichiers, le retour multicast local et trois images AVC successives sans affichage. Elle utilise le profil LLVM 22 avec st_size à 72.

## 🔧 Reproduction privée

Avec Python 3.14.4 et xxd 2025-11-26, depuis la racine, définir SDK (export LLVM 22 stat72), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10) et placer create-fself dans le PATH. Utiliser une sortie neuve et un chemin sans espaces.

```bash
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a05
```

Empreintes SHA-256 utilisées pour A05

- Manifeste SDK `f8d65180460a1fbc6a0730f4bf9f6a46aaee289207420bb62876a1568bd1fd27`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.

## 🧪 Lecture

Installer uniquement PS4-Kit-VD2-A05.pkg et lancer PS4 Kit - Videodec2 A05 une fois. Le retour au menu est attendu. En cas d’erreur, relever le code sans relancer.

Lire le dernier bloc VD2A05 de `/data/ps4-kit/vd2-168.log`.

- `NET PASS` exige adhésion au groupe 239.255.0.42, envoi sur port éphémère, réception du contenu attendu, retrait et fermeture. Attente de 1,2 seconde maximum dans poll. Ce test local ne valide ni un pair distant ni DNS-SD.
- A05 exige les macros SDK corrigées 12/13 à la compilation Orbis. Aucune seconde paire codée en dur à l’exécution.
- SIZE PASS exige 4 099 octets via écriture, position de fin, stat et fstat, sans altération des gardes. Le fichier temporaire est créé en exclusivité puis supprimé.
- Après BEGIN, contrôler AVC_CREATE, trois DECODE et au besoin jusqu’à trois FLUSH. Les trois tranches I du [témoin](../../docs/avc-idr.md) ont des luminances distinctes. Seule la première est une IDR. Six surfaces indépendantes, une page supplémentaire par surface et trois entrées restent réservées jusqu’à AVC_DELETE.
- Attendre trois NV12_PASS de 115 200 octets chacun, PTS 90000, 93600 et 97200 dans cet ordre, FRAMES 3 et END PASS après restitution. Le champ bytes de PTS contient la valeur brute de l’horodatage. Réseau et taille ont leurs propres verdicts.
- Les limites restent de 16 Mio pour la file, 32 Mio par zone du décodeur et 8 Mio par surface avant arrondi à 16 Kio. En cas de propriété ambiguë, aucune libération manuelle du tampon encore utilisé.

Ce test ne qualifie ni images P/B ni synchronisation audio ni lecture prolongée. Un journal absent ou incomplet reste indéterminé. Ne pas relancer après une erreur. A04 reste reproductible au commit 466b529.
