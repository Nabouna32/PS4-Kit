# 🎬 Qualifier la lecture vidéo sur PS4

> Version : 1.0 | Dernière mise à jour : 2026-12-21 04:47 (Europe/Paris)

## 📌 Résumé

Progresser de l’AVC matériel vers la lecture longue, puis comparer les codecs et les voies logicielles. Mesurer séparément le décodage, la conversion et la présentation. Le suivi opérationnel reste dans [#93](https://github.com/Nabouna32/PS4-Kit/issues/93) et [#188](https://github.com/Nabouna32/PS4-Kit/issues/188).

## 🧭 Ordre de qualification

1. **AVC 720p puis 1080p**. Commencer par un témoin déterministe puis augmenter la complexité, les mouvements, les références et la durée. Vérifier le recadrage des lignes de remplissage, les PTS et la restitution après copie. Comparer les tailles de pool avant de fixer un minimum.
2. **Lecture interactive**. Vérifier le drain en fin de flux, la recherche temporelle avec reprise sur image de référence et le changement de flux ou de résolution. Détecter les anciennes images après réinitialisation. Mesurer synchronisation audio/vidéo et pertes au niveau du lecteur.
3. **API commune**. Stabiliser le contrat sur le format, la capacité, les pas, les alignements, la synchronisation, la propriété et les erreurs. Garder la copie NV12 tant que la fin de lecture par le GPU et la restitution sans copie ne sont pas prouvées.
4. **4K et codecs supplémentaires**. Distinguer une source 3840 × 2160, sa réduction vers 1080p et la sortie UHD réelle sur Pro. Une réduction après décodage laisse le coût de décodage intégral. Relever le modèle de console. Ne pas généraliser un résultat Pro aux autres PS4.

## 🧪 Voies à comparer

| Flux | Première voie | Limite à vérifier |
|---|---|---|
| H.264 / AVC | Videodec2, sortie NV12 | Profil, niveau, résolution, références et cadence |
| H.265 / HEVC | Décodeur FFmpeg, 8 et 10 bits | Disponibilité effective d’une interface matérielle et coût CPU |
| AV1 | FFmpeg avec libdav1d | Coût CPU, profondeur et intérêt d’une assistance GPU |
| VP9 | Comparer FFmpeg et libvpx | Débit, profil et mémoire |
| MPEG-2 | FFmpeg | Entrelacement et coût de conversion |

Sony documente la [lecture de certains MP4 4K sur PS4 Pro](https://blog.fr.playstation.com/?p=71365) et les [profils acceptés par le lecteur système](https://www.playstation.com/fr-be/support/hardware/play-video-music-discs-usb-drives/). Cela ne garantit pas les mêmes capacités dans Videodec2. Aucune accélération HEVC ou AV1 accessible au Kit n’est établie ici.

[FFmpeg expose libdav1d](https://ffmpeg.org/ffmpeg-codecs.html#libdav1d). [Netflix et YouTube ont étudié le décodage AV1 assisté par GPU sur consoles](https://netflixtechblog.com/bringing-av1-streaming-to-netflix-members-tvs-b7fc88e42320). Avant tout portage, vérifier licences, disponibilité des interfaces, coût des transferts et gain mesuré face au CPU.

## 📐 Protocole de mesure

- Fixer les versions, empreintes, modèle, résolution visible et codée, profil, profondeur, débit du fichier, cadence et durée. Tester 24/25/30 puis 50/60 images/s selon la cible.
- Comparer à une référence logicielle. Relever les erreurs de pixels par plan, pertes, doublons, ordre des PTS, temps par image et dépassements du budget. À 25 images/s, le budget est de 40 ms.
- Séparer débit maximal hors affichage, cadence présentée et synchronisation réelle. Relever les coûts du décodeur, du drain, des copies et des conversions. Mesurer mémoire réservée, pic réellement observé et dérive sur la durée séparément.
- Sur CPU Jaguar, vérifier les instructions réellement disponibles et les chemins SIMD compilés. Comparer assembleur, nombre de threads et parallélisme par image ou par tuile. Réserver du temps au son, au rendu et au système.
- Tester la conversion couleur et la mise à l’échelle GPU en conservant une référence CPU. Distinguer NV12 et [P010](nv12.md), profondeur 10 bits et chaîne HDR effective. Vérifier plage, matrice et transfert avant de conclure.
- Conserver les échecs et indiquer les limites par modèle. Aucune promesse de temps réel sur la seule réussite d’une compilation.

## 🤝 Répartition

PS4 Kit fournit les primitives Orbis, les sondes génériques et les mesures de capacité. Les intégrateurs choisissent les bibliothèques et les réglages du lecteur. Toute remontée doit préciser les conditions de l’essai et distinguer le résultat du Kit de celui du lecteur.
