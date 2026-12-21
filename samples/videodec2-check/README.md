# 🎞️ Videodec2 A07

> Version : 1.7 | Dernière mise à jour : 2026-12-21 03:58 (Europe/Paris)

La sonde KITV00178 sépare trois verdicts. SIZE contrôle les fichiers, NET55353 les réponses distantes et END le cycle AVC. L’essai réseau exige aussi les observations du PC.

## 🔧 Reproduction privée

Définir SDK (export PS4 Kit v2), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10), PEER_IP (IPv4 privée du PC témoin) et placer create-fself dans le PATH. Utiliser Python 3.14.4, xxd 2025-11-26 et une sortie neuve sans espaces. Le paquet contient l’adresse du témoin et reste privé.

```bash
python3 -B toolchain/test-avc-idr.py --sequence
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a07
```

## 📡 Témoin Windows

PowerShell 7.7.1 x64, depuis ce répertoire. Définir PC_IP sur la même interface que PEER_IP et PS4_HOST sur l’IPv4 de la console. L’autotest local n’implique aucune console.

```powershell
Add-Type -Path ./KitWitness.cs
[KitWitness]::Run('127.0.0.1','127.0.0.1',$true)
[KitWitness]::Run($env:PC_IP,$env:PS4_HOST,$false)
```

- Après confirmation de disponibilité, installer PS4-Kit-VD2-A07.pkg. Activer klog et attendre A07 READY du témoin réel avant de lancer une fois **PS4 Kit - Videodec2 A07**. Le témoin attend au plus 180 secondes.
- Attendre le retour au menu. En cas d’erreur, ne pas relancer. Lire le dernier bloc VD2A07 de `/data/ps4-kit/vd2-178.log` et le corréler à klog.
- Les six couples BIND_ANY ou BIND_LOCAL puis TEST_BIND comparent les ports 0, 5353 et 55353 sans partage. Un refus ne bloque pas la suite. Les options candidates sont mesurées avant la liaison des sockets partagées sur 55353. Ce verdict ne qualifie pas 5353.
- Le PC filtre source, port et question de test. Chaque phase exige TTL 255 observé par Winsock et PEER_MASK 3 sur console. Le socket B reste lié pendant le retrait et la réouverture de A. Contrôler les trois JOIN, LEAVE et CLOSE. Les appels réseau indiquent le retour brut et errno dans bytes en cas d’erreur.
- SDK_IF et SDK_TTL mesurent les macros publiques sur un socket distinct. IF et TTL255 évaluent les options BSD candidates 9 et 10 avec 224.0.0.251 et UDP 55353. NET55353 PASS seul ne qualifie ni les macros publiques ni DNS-SD. Le test hôte simule les réponses sur boucle locale et rejette une réponse périmée.

## 🎬 Vidéo et fichiers

- SIZE PASS exige 4 099 octets via écriture, position de fin, stat et fstat, gardes intactes.
- Entrées I-P-B avec PTS 90000, 97200, 93600 et DTS 86400, 90000, 93600. Sorties attendues en ordre de présentation I-B-P.
- Contrôler AVC_CREATE, trois DECODE et jusqu’à trois FLUSH pour récupérer les trois sorties du [témoin IDR-B-P](../../docs/avc-idr.md). Chaque NV12_PASS vérifie 115 200 octets visibles, PTS 90000, 93600 et 97200 dans cet ordre. Contrôler FRAMES 3, AVC_DELETE, restitution puis END PASS.
- Relever AVC_ALIGN, SLOT_BYTES, PITCH, RAW_STRIDE et STRIDE. SURFACE associe l’appel (rc, depuis zéro) à la surface rendue (bytes). Six surfaces distinctes arrondies à 16 Kio avec une page supplémentaire chacune et trois entrées restent réservées jusqu’à destruction du décodeur. Aucune libération manuelle en cas de propriété ambiguë.
- Les limites restent de 16 Mio pour la file, 32 Mio par zone du décodeur et 8 Mio par surface avant arrondi. Le minimum de surfaces, le recyclage anticipé, le drain à vide, les chaînes de B, la recherche temporelle et la lecture prolongée restent inconnus. A06 reste reproductible à la révision 9d544e5.

## 🔍 Provenance

Empreintes SHA-256 utilisées pour A07

- Manifeste SDK `834dfda7ae83602547c40cd67281bd7fc1201ec79d7cd5d95ae80c3013184bfe`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.
