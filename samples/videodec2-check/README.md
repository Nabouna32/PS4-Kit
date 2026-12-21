# 🎞️ Videodec2 A01

> Version : 1.0 | Dernière mise à jour : $(TZ=Europe/Paris date '+%F %R') (Europe/Paris)

La sonde KITV00156 interroge la taille de mémoire partagée demandée par Videodec2. Elle ne réserve aucune file GPU et quitte après la requête. Aucun export public du SDK ne change.

## 🔧 Reproduction privée

Depuis la racine, définir SDK (export LLVM 22 natif), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10) et placer create-fself dans le PATH. Utiliser une sortie neuve et un chemin sans espaces.

```bash
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a01
```

Empreintes SHA-256 utilisées pour A01

- Manifeste SDK `78cac2a55224e183836611e9698859001cd41fb24b27af01a0ca2d6e14f2090a`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.

## 🧪 Lecture

Installer uniquement PS4-Kit-VD2-A01.pkg et lancer PS4 Kit - Videodec2 A01 une fois. Le retour au menu est attendu. En cas d’erreur, relever le code sans relancer.

Lire le dernier bloc VD2A01 de `/data/ps4-kit/vd2-156.log`. Attendre BEGIN, LOAD et QUERY avec rc nul, une taille positive pour QUERY puis END PASS. Un journal absent ou incomplet reste indéterminé. Examiner alors le journal système si disponible.
