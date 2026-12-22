# 🎞️ Videodec2 A14

> Version : 1.18 | Dernière mise à jour : 2026-12-22 10:54 (Europe/Paris)

## 📌 Résumé

La sonde décode 510 images 1920 × 1080 sur un seul décodeur avec quatre surfaces. Debug et qualification mesurent le débit hors affichage, sans audio ni trafic de test réseau. Pour reproduire les essais UDP de la sonde A09, consulter la révision dc44bea.

## 🎛️ Modes de la sonde

Utiliser la [commande build](../../README.md#-modes-de-compilation). Les trois paquets sont compilés avec `-O2` et conservent les contrôles de taille, les PTS, la copie NV12, la propriété des surfaces, les erreurs et la restitution.

| Mode | Identifiant | Suivi vidéo | Pixels |
|---|---|---|---|
| release | KITR00199 | Verdict et erreurs sur fichier | Copie |
| debug | KITD00199 | Klog et intervalles différés | Copie |
| qualification | KITQ00199 | Klog et intervalles différés | Copie et BLAKE2s |

Le paquet release exclut les mesures vidéo et désactive la sortie noyau à la liaison, y compris les messages du tas commun. Le canal renvoie `-ENOTSUP`. Les contrôles et les retours du runtime restent actifs. Aucun débit interne ne peut être déduit de ce paquet. Le SDK permanent ne change pas.

## 🔧 Reproduction privée

Définir SDK (export PS4 Kit v2 avec les deux modes applicatifs), OPENORBIS (0.5.4 pour les ressources et outils du PKG, bibliothèques résolues dans SDK), PKGTOOL (LibOrbisPkg .NET 10) et placer create-fself dans le PATH. Utiliser Python 3.14.4, FFmpeg 7.0.2, xxd 2025-11-26 et une sortie neuve sans espaces. Le contrôle FFmpeg écrit temporairement 1 586 304 000 octets.

```bash
export FFMPEG=/chemin/vers/ffmpeg
bash samples/videodec2-check/test.sh
./ps4-kit build qualification /tmp/kit-vd2-a14
```

Pour réutiliser les entrées vérifiées, définir `VD2_REFERENCE` avec le chemin absolu du dossier produit par une première compilation. Les deux fichiers sequence.h264 et sequence.inc sont vérifiés par SHA-256. Une divergence bloque la construction.

Le test hôte conserve les régressions réseau et fichiers. Le paquet est compilé avec VIDEO_ONLY. Deux mires testsrc2 en mouvement opposé sont mélangées et encodées par libx264 en AVC Main 4.0 à 25 images/s. Le flux procédural de 20,4 s contient dix GOP fermés de 51 images (10 IDR, 250 P et 250 B). Le débit mesuré est de 8 067 799 bit/s. Cette charge exerce la prédiction et les changements de GOP, sans reproduire la diversité de films naturels.

Le [générateur](../../toolchain/test-avc-a13.py) verrouille le flux Annex B et les références par SHA-256. FFmpeg 7.0.2 statique Linux x86-64 (SHA-256 `e7e7fb30477f717e6f55f9180a70386c62677ef8a4d4d1a5d948f4098aa3eb99`) vérifie les sorties en ordre de présentation. Le contrôle croise les types de tranches dans le flux et les images décodées. En qualification, la sonde compare chaque copie compacte entière à son empreinte BLAKE2s-256 Python. Seuls 16 320 octets d’empreintes sont embarqués. Le test hôte relit les pixels bruts temporaires avec un pas simulé de 1936.

## 📐 Zone visible NV12

Le scénario teste une image codée sur 1088 lignes avec huit lignes masquées en bas. La sonde accepte une hauteur annoncée de 1080 ou 1088, exige la capacité de la surface codée et copie 1080 lignes Y puis 540 lignes UV à partir de la ligne 1088. Elle ignore le remplissage de chaque ligne. Les empreintes couvrent les 3 110 400 octets visibles. Toute divergence arrête le test. Le plafond de sécurité par zone interne passe à 64 Mio pour la résolution supérieure. Les tailles réelles restent celles demandées par le décodeur.

## 🧪 Essai PS4

- Après confirmation de disponibilité, installer le paquet du mode choisi et vérifier son identifiant. En debug ou qualification, attendre la capture klog avant un lancement unique.
- Attendre le retour au menu. En cas d’erreur, ne pas relancer. Lire le dernier bloc VD2A14 de `/data/ps4-kit/vd2-199.log` du mode choisi et le corréler à klog si actif. En release, vérifier le verdict final et les erreurs.
- En debug et qualification, contrôler FRAMES 510, NV12_BYTES 1586304000, PTS de 90000 à 1922400 par pas de 3600, puis AVC_DELETE, restitution et END PASS. Le journal échantillonne les PTS, le programme vérifie chaque sortie.
- Vérifier le compte des sorties après vidange et les retours de chaque allocation. Un drain complet signifie ici que les 510 sorties attendues sont reçues, sans appel supplémentaire après la dernière. Une surface acceptée reste indisponible jusqu’au retour identifié, à la copie compacte et à la vérification des métadonnées. Une offre non acceptée reste réservée. POOL_EXHAUSTED interrompt la séquence. Aucune libération manuelle en cas de propriété ambiguë.

## 🔁 Validation concurrente

En qualification, le décodeur publie chaque copie après vérification du PTS. Un thread dédié valide les empreintes dans l’ordre sans accéder aux surfaces. Les quatre emplacements privés (12 441 600 octets) sont indépendants des quatre surfaces. Le producteur attend la restitution si les quatre copies sont occupées. Il interrompt une réservation bloquée plus de cinq secondes. Le travailleur est attendu avant le verdict, y compris en cas d’échec. La durée de sortie inclut l’attente de place. Le débit final inclut la vidange de la file et la jonction du thread.

Comparer au [témoin séquentiel A13](https://github.com/Nabouna32/PS4-Kit/issues/195) sur la même référence. Debug et release n’ont ni travailleur ni empreinte. La référence du générateur conserve son nom A13.

## ⏱️ Analyse des intervalles

Après [A12](https://github.com/Nabouna32/PS4-Kit/issues/193), les traces périodiques sont différées jusqu’à la fin du chronométrage. Les détails restent en mémoire pendant la mesure. Après la dernière sortie, la sonde écrit 510 lignes préfixées par `A14 ` dans le fichier uniquement. Les exclure avant comparaison avec klog.

```bash
python3 -B samples/videodec2-check/analyse.py vd2-199.log
```

Fournir au script un bloc complet debug ou qualification, extrait du journal commun. Le script contrôle chaque exécution, les sommes et le nombre d’appels. Il présente les cumuls, le démarrage, la dernière sortie, le maximum et les intervalles supérieurs à deux fois la médiane hors démarrage. Chaque ligne commence par le numéro de sortie (à partir de 1), le nombre d’appels depuis la précédente et la surface rendue (à partir de 0). Les colonnes suivantes sont en microsecondes.

| Colonnes | Contenu |
|---|---|
| gap, decode, flush | Intervalle complet et cumuls séparés des appels DECODE et FLUSH, y compris les appels sans sortie. |
| read, copy, wait | Synchronisation avant lecture, copie compacte et réservation dans la file. |
| hash | Temps BLAKE2s en parallèle, exclu de la somme des phases du producteur. |
| release, info | Synchronisation après copie puis interrogation des métadonnées. |
| other | Solde incluant les contrôles et les lectures d’horloge. |

Le plus grand écart à la médiane de chaque phase (hors démarrage) indique où le temps a été observé. Une interruption système peut allonger n’importe quelle phase. Le premier intervalle inclut l’amorçage. Les traces postérieures à la dernière image sont hors mesure.

## 📐 Interprétation

| Marqueur | Mesure |
|---|---|
| ELAPSED_US, MILLI_FPS | Du premier envoi à la dernière image vérifiée, en µs et millièmes d’image/s. |
| DECODE_US, FLUSH_US, OUTPUT_US | Temps cumulé des appels DECODE et FLUSH, puis des contrôles, synchronisations, copies et métadonnées. Le temps des appels ne mesure pas seul le travail matériel asynchrone. |
| COPY_US, WAIT_US, SYNC_AND_INFO_US | Décomposition de OUTPUT_US en copie, réservation et reste des contrôles. |
| HASH_US, VALIDATED | Temps cumulé du travailleur et nombre de copies conformes. Exiger 510 en qualification. |
| QUEUE_PEAK, QUEUE_STALLS | Occupation maximale à la réservation et nombre de réservations trouvant la file pleine. |
| DRAIN_US | Temps entre la dernière publication et la fin de la jonction. ELAPSED_US est la somme des intervalles et de cette vidange. |
| MAX_GAP_US, GAPS_OVER_40MS | Plus grand intervalle et nombre d’intervalles supérieurs à 40 ms, premier délai inclus. |
| SLOT_RETURNS, RECYCLED | Sorties par surface et nombre de retours après son premier usage. |
| REOFFERS, FLUSHES | Nouvelles propositions de surfaces rendues et appels de vidange. |

Les compteurs de durée utilisent sceKernelGetProcessTime. Les PTS représentent une cadence de 25 images/s. Le traitement tourne sans temporisation. Un débit élevé sur ce flux ne démontre ni lecture de film en temps réel ni synchronisation audio/vidéo.

Pour les allocations explicites, additionner la file MAP, les trois zones AVC_MAP du décodeur, le dernier AVC_MAP regroupant entrées et surfaces, ainsi que CPU_COPY_AND_REFERENCE et SAMPLE_BYTES. INPUT_BYTES et SLOT_BYTES détaillent le dernier bloc, sans les ajouter une seconde fois. STREAM_BYTES mesure séparément le flux dans le binaire. Ces mesures excluent notamment le binaire, la pile et les allocations internes inconnues. Les entrées restent immuables jusqu’à la destruction. La [suite du parcours](../../docs/video-codecs.md) distingue les limites de cette sonde et les capacités à mesurer.

## 🔍 Provenance

Empreintes SHA-256 pour A14 avec le SDK c42a297

- Manifeste SDK `2bf6080f39429aee6c39cdca08785279c93f899ab94550aef87412a9cc86641b`
- create-fself `eb53bfdddf95f70513eff8c75ea96173423bb7adb229052ea1b19a0755eeae99`
- PkgTool.Core.dll `141135718309b1a7713573bbdd0a7c1093a857eb9644dc37bb902bbde39afc70`

La disposition candidate de 24 octets est recoupée avec [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca139265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec2.h) et [OpenNOW](https://github.com/iHaiDeeZ/OpenNOW-PS4/blob/099731268c328c829e56b88ba9ffef5ad2d14f0c/src/stream/ps4_video_decoder.cpp). Le module 0xCF figure dans OpenOrbis. Le lien seul ne prouve pas cette interface.
