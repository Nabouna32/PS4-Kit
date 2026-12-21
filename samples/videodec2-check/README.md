# 🎞️ Videodec2 A02

> Version : 1.1 | Dernière mise à jour : 2026-12-21 02:23 (Europe/Paris)

La sonde KITV00158 teste le retour local d’un datagramme multicast puis crée et libère une file de calcul Videodec2. Aucun décodeur ni rendu. Les deux verdicts sont indépendants.

## 🔧 Reproduction privée

Depuis la racine, définir SDK (export LLVM 22 natif), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10) et placer create-fself dans le PATH. Utiliser une sortie neuve et un chemin sans espaces.

```bash
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a02
```

Empreintes SHA-256 utilisées pour A02

- Manifeste SDK `78cac2a55224e183836611e9698859001cd41fb24b27af01a0ca2d6e14f2090a`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.

## 🧪 Lecture

Installer uniquement PS4-Kit-VD2-A02.pkg et lancer PS4 Kit - Videodec2 A02 une fois. Le retour au menu est attendu. En cas d’erreur, relever le code sans relancer.

Lire le dernier bloc VD2A02 de `/data/ps4-kit/vd2-158.log`.

- `NET PASS` exige adhésion au groupe 239.255.0.42, envoi sur port éphémère, réception du contenu attendu, retrait et fermeture. Attente de 1,2 seconde maximum dans poll. Ce test local ne valide ni un pair distant ni DNS-SD.
- À partir de BEGIN, vérifier LOAD, QUERY, ALLOC, MAP, CREATE, RELEASE, UNMAP et FREE. `END PASS` porte uniquement sur Videodec2.
- La taille est arrondie à 16 Kio et limitée à 16 Mio. En cas de propriété ambiguë ou de refus de restitution, la sonde quitte sans libérer manuellement les ressources susceptibles d’être encore utilisées.

Un journal absent ou incomplet reste indéterminé. Ne pas relancer après une erreur. La sonde précédente A01 reste reproductible au commit 7390f77.
