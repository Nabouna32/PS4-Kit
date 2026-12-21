# 🔊 AudioOut et horloge PCM

> Version : 1.0 | Dernière mise à jour : 2026-12-21 10:00 (Europe/Paris)

## 📌 Résumé

Le kit fournit des compteurs PCM indépendants du contenu et du périphérique physique. Le profil de travail MAIN est stéréo 48 kHz. Une ouverture réussie et une mesure par sortie restent nécessaires avant toute annonce de compatibilité matérielle.

## 🎛️ Périmètre du contrat

| Voie | Format candidat | Preuve et limite |
|---|---|---|
| MAIN | S16 stéréo, 48 kHz, blocs de 256 trames | Exemple audio-wav dans OpenOrbis 0.5.4 et code consommateur |
| MAIN | Float32 stéréo, mêmes cadence et blocs | Constante déclarée et voie du consommateur. Vérifier ouverture et restitution |
| HDMI, téléviseur, casque | Routage du système à observer | MAIN ne désigne pas un connecteur physique |
| Manette, multicanal, flux compressés | Non qualifiés | Aucun choix implicite de port, conversion ou passthrough |

Les en-têtes orbis/AudioOut.h et orbis/_types/audio_out.h du candidat nomment MAIN et les formats mono et stéréo S16 et flottant. Une constante ne fixe pas les combinaisons admises par port. Le [témoin](../toolchain/test-audio.c) lie Open, Output, GetLastOutputTime et Close avec `-lSceAudioOut`. Vérifier unité, origine, progression et discontinuités de l’horodatage natif avant toute comparaison. Le port système ne renseigne pas sur le transport Bluetooth.

## ⏱️ Mesurer une file

Inclure `<ps4-kit/audio.h>`. Utiliser une horloge par file et sérialiser les appels. Les fonctions retournent 1 sur succès et 0 sur refus. Les temps sont monotones en microsecondes. Une trame PCM contient les deux canaux.

1. Après ouverture, appeler `ps4_kit_audio_start` avec le format choisi, 2 canaux, 48000 Hz, la capacité réelle de la file en trames et son origine temporelle. La capacité applicative ne fixe pas la taille de bloc du périphérique.
2. Enregistrer les trames admises avec `ps4_kit_audio_queue`. Appeler `ps4_kit_audio_advance` à chaque demande constatée avec le **nombre incrémental** de trames demandées, silence inclus. Ne pas compter deux fois une trame. Le retour de Output ne prouve pas sa restitution physique.
3. `ps4_kit_audio_delay` calcule le stock en microsecondes, arrondi vers le bas. 256 trames représentent 5 333 µs. `missing_frames` cumule la sous-alimentation. `drift_us` mesure la durée de la demande moins celle de référence. Un résultat positif indique une demande en avance. Pour la synchronisation vidéo, confronter séparément les PTS à une référence commune validée.
4. Si le tampon est conservé, utiliser pause et resume. La reprise recale la dérive. Si la sortie disparaît, utiliser lost avec le code natif, fermer la ressource détenue puis redémarrer les compteurs après réouverture. Toute file abandonnée doit être invalidée.

## 🧪 Validation #214

Sur hôte, la simulation de 60 000 demandes de 480 trames espacées de 9 999 µs donne 60 000 µs de dérive injectée. Le scénario de famine produit 44 trames manquantes. Ces chiffres ne mesurent aucune sortie PS4.

- [ ] Après accord, vérifier MAIN stéréo par format, relever le retour natif et la route système. Tester casque si disponible.
- [ ] Mesurer sur un témoin audio/vidéo synthétique les écarts de présentation et la latence de sortie avec une référence externe adaptée. Relever uniquement compteurs et durées.
- [ ] Simuler une file vide, interrompre, reprendre et changer de sortie. Vérifier absence de doublons et de mesures périmées.
- [ ] Ne tester le multicanal ou un port manette qu’après avoir établi un contrat typé et une configuration compatible.
