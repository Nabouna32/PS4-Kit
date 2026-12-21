# 🎞️ Videodec2 A10

> Version : 1.11 | Dernière mise à jour : 2026-12-21 04:50 (Europe/Paris)

## 📌 Résumé

KITV00189 décode 301 images 1280 × 720 sur un seul décodeur avec quatre surfaces. Le paquet mesure le débit hors affichage, sans audio ni trafic de test réseau. Pour reproduire les essais UDP de la sonde A09, consulter la révision dc44bea.

## 🔧 Reproduction privée

Définir SDK (export PS4 Kit v2 c42a297), OPENORBIS (0.5.4 verrouillé), PKGTOOL (LibOrbisPkg .NET 10) et placer create-fself dans le PATH. Utiliser Python 3.14.4, FFmpeg 7.0.2, xxd 2025-11-26 et une sortie neuve sans espaces. Le contrôle FFmpeg écrit temporairement 416 102 400 octets.

```bash
python3 -B toolchain/test-avc-720p.py
bash samples/videodec2-check/test.sh
bash samples/videodec2-check/build.sh /tmp/kit-vd2-a10
```

Le test hôte conserve les régressions réseau et fichiers. Le paquet est compilé avec VIDEO_ONLY. Le générateur produit une IDR puis 150 couples P-B, sans remise à zéro. Le premier bloc varie, les B interpolent les deux références. La référence logicielle vérifie chaque octet en ordre de présentation. Le flux est volontairement peu complexe.

## 🧪 Essai PS4

- Après confirmation de disponibilité, installer PS4-Kit-VD2-A10.pkg. Attendre la confirmation de capture klog avant un lancement unique de **PS4 Kit - Videodec2 A10**.
- Attendre le retour au menu. En cas d’erreur, ne pas relancer. Lire le dernier bloc VD2A10 de `/data/ps4-kit/vd2-189.log` et le corréler à klog.
- Contrôler FRAMES 301, NV12_BYTES 416102400, PTS de 90000 à 1170000 par pas de 3600, puis AVC_DELETE, restitution et END PASS. Le journal échantillonne les PTS, le programme vérifie chaque sortie.
- Une surface acceptée reste indisponible jusqu’au retour identifié, à la copie compacte, au contrôle des pixels et à la vérification des métadonnées. Une offre non acceptée reste réservée. POOL_EXHAUSTED interrompt la séquence. Aucune libération manuelle en cas de propriété ambiguë.

## 📐 Interprétation

| Marqueur | Mesure |
|---|---|
| ELAPSED_US, MILLI_FPS | Du premier envoi à la dernière image vérifiée, en µs et millièmes d’image/s. Inclut les traces intermédiaires. |
| API_US, VERIFY_US | Temps cumulé des appels DECODE et FLUSH, puis des contrôles, synchronisations, copies et métadonnées. Le temps des appels ne mesure pas seul le travail matériel asynchrone. |
| MAX_GAP_US, GAPS_OVER_40MS | Plus grand intervalle et nombre d’intervalles supérieurs à 40 ms, premier délai inclus. |
| SLOT_RETURNS, RECYCLED | Sorties par surface et nombre de retours après son premier usage. |
| REOFFERS, FLUSHES | Nouvelles propositions de surfaces rendues et appels de vidange. |

Les compteurs de durée utilisent sceKernelGetProcessTime. Les PTS représentent une cadence de 25 images/s. Le traitement tourne sans temporisation. Un débit élevé sur ce flux ne démontre ni lecture de film en temps réel ni synchronisation audio/vidéo.

Pour les allocations explicites, additionner la file MAP, les trois zones AVC_MAP du décodeur, le dernier AVC_MAP regroupant entrées et surfaces, et CPU_COPY_AND_REFERENCE. INPUT_BYTES et SLOT_BYTES détaillent le dernier bloc, sans les ajouter une seconde fois. Ces mesures excluent notamment le binaire, la pile et les allocations internes inconnues. Les entrées restent immuables jusqu’à la destruction. La [suite du parcours](../../docs/video-codecs.md) distingue les limites de cette sonde et les capacités à mesurer.

## 🔍 Provenance

Empreintes SHA-256 pour A10 avec le SDK c42a297

- Manifeste SDK `2bf6080f39429aee6c39cdca08785279c93f899ab94550aef87412a9cc86641b`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.
