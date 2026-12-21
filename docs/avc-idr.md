# 🎞️ Première image AVC de référence

> Version : 1.3 | Dernière mise à jour : 2026-12-21 03:53 (Europe/Paris)

Le [test hôte](../toolchain/test-avc-idr.py) génère un flux Annex B à une seule image progressive de 320 × 240 pixels. Il vérifie son empreinte avant émission. Les blocs I_PCM contiennent directement les échantillons, sans incertitude sur la quantification.

## 🧪 Reproduction

Depuis la racine, avec Python 3.14.4 et FFmpeg 7.0.2 dans le PATH pour la première commande uniquement,

```bash
python3 -B toolchain/test-avc-idr.py
python3 -B toolchain/test-avc-idr.py --emit image.h264
```

Le premier mode décode en logiciel et compare chaque octet aux valeurs attendues en ordre de balayage. Le second crée un fichier sans écrasement. Le flux contient SPS, PPS et IDR Constrained Baseline niveau 3.0. La luminance varie sur les deux axes, U par ligne de blocs et V par colonne.

## 🔬 Comparaison sur retour de cible

Après validation du format, du droit de lecture CPU et de la synchronisation, extraire uniquement les lignes visibles sans remplissage. Pour NV12, conserver 240 lignes Y puis 120 lignes UV de 320 octets chacune.

```bash
python3 -B toolchain/test-avc-idr.py --check image.nv12
```

Le code de sortie zéro exige exactement 115 200 octets conformes. Un écart indique le plan et la première position divergente. Conserver séparément les preuves du décodeur utilisé et du cycle de restitution. Ce témoin ne mesure ni les performances ni le traitement des images dépendantes.

## 🎞️ Séquence A07

Avec `--sequence`, le flux Main encode IDR, P puis B. La P remplace le premier bloc Y de valeur 32 par 48 et conserve les 299 autres blocs par P_SKIP. La B combine les deux références avec vecteurs nuls, poids égaux et aucun résidu. FFmpeg doit rendre I, B puis P avec 32, 40 et 48 dans le premier bloc. UV reste identique. Ajouter `--emit sequence.h264` pour produire les unités et leurs longueurs. La séquence IDR-P-P reste reproductible à la révision 9d544e5.
