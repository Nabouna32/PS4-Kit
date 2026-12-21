# 🎞️ Videodec2 A03

> Version : 1.2 | Dernière mise à jour : 2026-12-21 02:30 (Europe/Paris)

La sonde KITV00161 teste le retour local d’un datagramme multicast puis crée et libère une file de calcul et un décodeur AVC Videodec2. Aucun flux envoyé, aucune image produite. Les deux verdicts sont indépendants.

## 🔧 Reproduction privée

Depuis la racine, définir SDK (export LLVM 22 natif), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10) et placer create-fself dans le PATH. Utiliser une sortie neuve et un chemin sans espaces.

```bash
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a03
```

Empreintes SHA-256 utilisées pour A03

- Manifeste SDK `78cac2a55224e183836611e9698859001cd41fb24b27af01a0ca2d6e14f2090a`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.

## 🧪 Lecture

Installer uniquement PS4-Kit-VD2-A03.pkg et lancer PS4 Kit - Videodec2 A03 une fois. Le retour au menu est attendu. En cas d’erreur, relever le code sans relancer.

Lire le dernier bloc VD2A03 de `/data/ps4-kit/vd2-161.log`.

- `NET PASS` exige adhésion au groupe 239.255.0.42, envoi sur port éphémère, réception du contenu attendu, retrait et fermeture. Attente de 1,2 seconde maximum dans poll. Ce test local ne valide ni un pair distant ni DNS-SD.
- Sur PS4, `BSD PASS` mesure la même opération sur une seconde socket avec les options 12/13 de [FreeBSD 9](https://github.com/freebsd/freebsd-src/blob/release/9.0.0/sys/netinet/in.h). Le premier essai utilise les constantes SDK 35/36. Un succès du second ne masque pas un échec du premier. Les en-têtes restent inchangés.
- Après BEGIN, contrôler LOAD, QUERY, ALLOC, MAP et CREATE pour la file. AVC_QUERY indique la taille maximale d’une image. AVC_CPU, AVC_GPU, AVC_SHARED et AVC_ALIGN décrivent les besoins retournés. Le candidat AVC High niveau maximal 5.1 utilise 1280 × 720, quatre références et une profondeur de un.
- Attendre AVC_CREATE puis AVC_DELETE et les restitutions de mémoire avant RELEASE, UNMAP et FREE. END PASS concerne uniquement la vidéo. Un échec réseau peut donc produire un code de sortie non nul même si le décodeur a été créé et détruit.
- Limites de 16 Mio pour la file et 32 Mio par zone du décodeur. En cas de propriété ambiguë ou de refus de destruction, laisser le processus se terminer sans libérer manuellement les ressources encore susceptibles de servir.

Un journal absent ou incomplet reste indéterminé. Ne pas relancer après une erreur. A02 reste reproductible au commit 7907215.
