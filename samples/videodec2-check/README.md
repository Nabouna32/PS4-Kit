# 🎞️ Videodec2 A08

> Version : 1.9 | Dernière mise à jour : 2026-12-21 04:22 (Europe/Paris)

La sonde KITV00180 sépare trois verdicts. SIZE contrôle les fichiers, NET_AUTO les réponses distantes et END le cycle AVC. L’essai réseau exige aussi les observations du PC.

## 🔧 Reproduction privée

Définir SDK (export PS4 Kit v2), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10), PEER_IP (IPv4 privée du PC témoin) et placer create-fself dans le PATH. Utiliser Python 3.14.4, xxd 2025-11-26 et une sortie neuve sans espaces. Le paquet contient l’adresse du témoin et reste privé.

```bash
python3 -B toolchain/test-avc-idr.py --sequence
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a08
```

## 📡 Témoin Windows

PowerShell 7.7.1 x64, depuis ce répertoire. Définir PC_IP sur la même interface que PEER_IP et PS4_HOST sur l’IPv4 de la console. L’autotest local n’implique aucune console.

```powershell
Add-Type -Path ./KitWitness.cs
[KitWitness]::Run('127.0.0.1','127.0.0.1',$true)
[KitWitness]::Run($env:PC_IP,$env:PS4_HOST,$false)
```

- Après confirmation de disponibilité, installer PS4-Kit-VD2-A08.pkg. Activer klog et attendre A08 READY du témoin réel avant de lancer une fois **PS4 Kit - Videodec2 A08**. Le témoin attend au plus 180 secondes.
- Attendre le retour au menu. En cas d’erreur, ne pas relancer. Lire le dernier bloc VD2A08 de `/data/ps4-kit/vd2-180.log` et le corréler à klog.
- Les six couples BIND_ANY ou BIND_LOCAL puis TEST_BIND comparent les ports 0, 5353 et 55353 sans partage. Un refus ne bloque pas la suite. PORT_WIRE reconstruit la valeur à partir des deux octets transmis à bind. Ce verdict ne qualifie pas 5353.
- Le PC filtre la source et la question de test sur 55353. Il répond au groupe sur le port automatique observé. Comparer ce port à AUTO_PORT. Chaque phase exige TTL 255 observé par Winsock, PEER_OK sur console, JOIN, LEAVE et CLOSE réussis. Une nouvelle socket est ouverte pour la seconde phase. Les erreurs réseau donnent errno dans bytes.
- La sonde exige les [macros IPv4 du SDK corrigé](../../docs/sdk-llvm22.md) sur Orbis. IF et TTL255 tracent leur application au socket de chaque phase. Le témoin écoute sur 224.0.0.251 et UDP 55353. NET_AUTO PASS ne qualifie pas DNS-SD. Le test hôte simule les réponses sur boucle locale et rejette une réponse périmée.

## 🎬 Vidéo et fichiers

- SIZE PASS exige 4 099 octets via écriture, position de fin, stat et fstat, gardes intactes.
- Entrées I-P-B-P-B-P-B, PTS 90000, 97200, 93600, 104400, 100800, 111600, 108000. DTS croissants de 86400 à 108000 par pas de 3600.
- Contrôler AVC_CREATE, sept DECODE et jusqu’à sept FLUSH pour récupérer les sept sorties du [témoin IDR-B-P-B-P-B-P](../../docs/avc-idr.md). Chaque NV12_PASS vérifie 115 200 octets visibles, PTS de 90000 à 111600 par pas de 3600. Contrôler FRAMES 7, AVC_DELETE, restitution puis END PASS.
- Relever AVC_ALIGN, SLOT_BYTES, PITCH, RAW_STRIDE et STRIDE. SURFACE associe l’appel (rc, depuis zéro) à la surface rendue (bytes). Quatorze surfaces distinctes arrondies à 16 Kio avec une page supplémentaire chacune et sept entrées restent réservées jusqu’à destruction du décodeur. Aucune libération manuelle en cas de propriété ambiguë.
- Les limites restent de 16 Mio pour la file, 32 Mio par zone du décodeur et 8 Mio par surface avant arrondi. Le minimum de surfaces, le recyclage anticipé, le drain à vide, les chaînes de B, la recherche temporelle et la lecture prolongée restent inconnus. A07 reste reproductible à la révision 519f4ee.

## 🔍 Provenance

Empreintes SHA-256 du lancement historique A08 (sources f223f68, options candidates dans la sonde avant intégration au SDK)

- Manifeste SDK `834dfda7ae83602547c40cd67281bd7fc1201ec79d7cd5d95ae80c3013184bfe`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.
