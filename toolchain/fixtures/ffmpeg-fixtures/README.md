# Mires synthétiques FFmpeg

Médias de test créés pour #367, CC0-1.0, aucune œuvre tierce ni binaire exécutable. Les quatre petits fichiers (environ 18 Kio) sont conservés pour une qualification reproductible sans nécessiter un FFmpeg hôte préexistant. Les deux IVF AV1 sont extraits de la [source canonique commune](../../test-dav1d-fixtures.h), sans duplication.

Reproduction avec FFmpeg 7.0.2 (outil de référence SHA-256 e7e7fb30477f717e6f55f9180a70386c62677ef8a4d4d1a5d948f4098aa3eb99) :

```bash
ffmpeg -v error -f lavfi -i testsrc2=size=64x48:rate=3:duration=1 -frames:v 3 -pix_fmt yuv420p -c:v libx264 -preset ultrafast -crf 18 -threads 1 -movflags +faststart -n h264.mp4
ffmpeg -v error -f lavfi -i testsrc2=size=64x48:rate=3:duration=1 -frames:v 3 -pix_fmt yuv420p -c:v libvpx-vp9 -deadline good -cpu-used 4 -row-mt 0 -threads 1 -crf 25 -b:v 0 -n vp9.webm
ffmpeg -v error -f lavfi -i sine=frequency=1000:sample_rate=48000:duration=0.1 -c:a pcm_s16le -ac 1 -n pcm.wav
ffmpeg -v error -i pcm.wav -c:a aac -b:a 64k -ac 1 -n aac.m4a
```

Le script de qualification contrôle les empreintes des fichiers et des pixels/échantillons décodés. Les références AAC sont numériques (durée, fréquence, amplitude), car un arrondi différent est admissible. Aucun HEVC testé : l’ancienne référence n'a pas produit de résultat utilisable.
