# 🔊 AudioOut, mixage et horloge PCM

> Version : 1.8 | Dernière mise à jour : 2026-12-31 16:06 (Europe/Paris)

## 📌 Résumé

Le kit fournit des compteurs PCM indépendants du contenu et du périphérique physique. Le profil de travail MAIN est stéréo 48 kHz. Une ouverture réussie et une mesure par sortie restent nécessaires avant toute annonce de compatibilité matérielle.

## 🎛️ Périmètre du contrat

| Voie | Format candidat | Preuve et limite |
|---|---|---|
| MAIN | S16 stéréo, 48 kHz, blocs de 256 trames | Exemple audio-wav dans OpenOrbis 0.5.4 et code consommateur |
| MAIN | Float32 stéréo, mêmes cadence et blocs | Constante déclarée et voie du consommateur. Vérifier ouverture et restitution |
| HDMI, téléviseur, casque | Routage du système à observer | MAIN ne désigne pas un connecteur physique |
| Manette, multicanal, flux compressés | ⚪ Non qualifiés | Aucun choix implicite de port, conversion ou passthrough. [Sonde PCM huit slots #623](../samples/audio-multichannel-check/README.md) liée et en attente de qualification réelle. |

Les en-têtes orbis/AudioOut.h et orbis/_types/audio_out.h du candidat nomment MAIN et les formats mono et stéréo S16 et flottant. Une constante ne fixe pas les combinaisons admises par port. Le [témoin](../toolchain/test-audio.c) lie Open, Output, GetLastOutputTime et Close avec `-lSceAudioOut`. Vérifier unité, origine, progression et discontinuités de l’horodatage natif avant toute comparaison. Le port système ne renseigne pas sur le transport Bluetooth.

## 🔐 Posséder le port natif

Le [contrat C/C++ audio_port.h](../runtime/ps4-kit/audio_port.h) est distinct
des compteurs PCM. Une application sérialise les appels et fournit des
callbacks natifs d'ouverture, de configuration facultative, de sortie et
de fermeture. Un seul propriétaire par instance de port.

| État | Opération |
|---|---|
| Fermé | Ouverture et configuration requises avant de déclarer le port prêt. |
| Prêt | Seul le propriétaire peut soumettre un bloc. |
| Erreur de sortie | Aucun bloc rejoué ; seul le propriétaire peut demander la fermeture. |
| Fermeture incertaine | Aucun second appel natif ni réouverture automatique. |

Une erreur de configuration après ouverture provoque une seule tentative de
fermeture ; le code initial et celui de fermeture restent distincts. Un
handle natif 0 est valable, les retours négatifs sont des erreurs. Une
fermeture retournant un succès ne prouve pas la restitution physique des
ressources. L'appelant définit les paramètres du port, le format et les
opérations autorisées ; aucun accès matériel caché.

🟢 Contrat #791 disponible dans l’export actif et consommé par les adaptateurs AudioOut de Kodi et VLC. Le pilote SDL2 moderne utilise la même politique via les
fonctions génériques du Kit. Test C et C++ avec ASan/UBSan, liaisons Orbis
Debug/Release (quatre ELF), [doubles de son vrai pilote SDL2](../toolchain/test-sdl2-audio-glue.c)
avec initialisations refusées, propriétaire concurrent, échec de volume,
arrêt sans rejeu et fermeture incertaine ; le contrôle hôte complet passe.
Aucun test réel ni mesure de périphérique.

### 🧪 Essai matériel restant

- [ ] Après accord, ouvrir/fermer plusieurs fois le port MAIN stéréo, mesurer les retours et vérifier ouverture suivante, restitution et fermeture correcte.
- [ ] Vérifier arrêt propre et comportement après déconnexion réelle sans injection de panne, sans déduire une libération effective d'un simple retour.
- [ ] Tester le format et le routage indépendamment de cette politique.

## 🧩 Assembler les blocs PCM communs (#905)

Le nouvel en-tête MIT [pcm_block.h](../runtime/ps4-kit/pcm_block.h) rassemble les fragments de trames S16/F32 stéréo dans des blocs AudioOut de 256 trames. Il valide la taille de source, le décalage, le nombre de trames et l’absence de chevauchement avec l’objet de travail complet (tampon et compteurs). La vidange complète un bloc partiel par des zéros ; la remise à zéro n’émet aucun bloc. Un callback qui échoue n’est pas rejoué. Le témoin de chevauchement couvre aussi les deux champs de métadonnées : ancienne validation reproduite en échec avant correction, aucune mutation ni sortie pour ces entrées invalides. Le format, le pacing, la synchronisation, les compteurs d'application et la possession native restent séparés.

🟢 [Témoin C/C++](../toolchain/test-pcm-block.c) : ASan/UBSan, fragments de 1 et 512 trames, décalage, deux blocs et vidange du reliquat, erreurs de bornes/chevauchement, arrêt après échec de callback, S16/F32. Liens Orbis Debug/Release, C et C++ (quatre ELF), réussis sans exécution cible.

🟢 En-tête exporté par le Kit et consommé par Kodi (OrbisPcm.h) et VLC (outputs.hpp). Aucun changement de rythme ou de port audio imposé aux lecteurs ; les formats et parcours matériels non qualifiés restent à tester.

## ⏱️ Mesurer une file

Inclure `<ps4-kit/audio.h>`. Utiliser une horloge par file et sérialiser les appels. Les fonctions retournent 1 sur succès et 0 sur refus. Les temps sont monotones en microsecondes. Une trame PCM contient les deux canaux.

1. Après ouverture, appeler `ps4_kit_audio_start` avec le format choisi, 2 canaux, 48000 Hz, la capacité réelle de la file en trames et son origine temporelle. La capacité applicative ne fixe pas la taille de bloc du périphérique.
2. Enregistrer les trames admises avec `ps4_kit_audio_queue`. Appeler `ps4_kit_audio_advance` à chaque demande constatée avec le **nombre incrémental** de trames demandées, silence inclus. Ne pas compter deux fois une trame. Le retour de Output ne prouve pas sa restitution physique.
3. `ps4_kit_audio_delay` calcule le stock en microsecondes, arrondi vers le bas. 256 trames représentent 5 333 µs. `missing_frames` cumule la sous-alimentation. `drift_us` mesure la durée de la demande moins celle de référence. Un résultat positif indique une demande en avance. Pour la synchronisation vidéo, confronter séparément les PTS à une référence commune validée.
4. Si le tampon est conservé, utiliser pause et resume. La reprise recale la dérive. Si la sortie disparaît, utiliser lost avec le code natif, fermer la ressource détenue puis redémarrer les compteurs après réouverture. Toute file abandonnée doit être invalidée.

Une file active ou suspendue incohérente (capacité nulle ou dépassée, format/cadence invalide, origine après le dernier instant, intervalle ou compteur hors borne) est refusée avant mutation ou calcul du délai (#653). Le code de perte permet toujours d'invalider une file active. Le témoin #653 échoue sur l'ancien en-tête (délai accepté malgré un stock invalide). Avec le correctif : sept états incohérents et deux bornes extrêmes, simulation existante sur 60 000 demandes, ASan/UBSan C et C++ réussis. Liaisons Orbis ciblées avec l'en-tête candidat et SDK 1813019/LLVM 23.1.8 : Debug C/C++ 789 208/789 936 octets, Release C/C++ 763 280/763 328 octets. Pas d'export SDK ni d'exécution sur PS4.

## 🧪 Validation #214

Sur hôte, la simulation de 60 000 demandes de 480 trames espacées de 9 999 µs donne 60 000 µs de dérive injectée. Le scénario de famine produit 44 trames manquantes. Ces chiffres ne mesurent aucune sortie PS4.

- [ ] Après accord, vérifier MAIN stéréo par format, relever le retour natif et la route système. Tester casque si disponible.
- [ ] Mesurer sur un témoin audio/vidéo synthétique les écarts de présentation et la latence de sortie avec une référence externe adaptée. Relever uniquement compteurs et durées.
- [ ] Simuler une file vide, interrompre, reprendre et changer de sortie. Vérifier absence de doublons et de mesures périmées.
- [ ] Ne tester le multicanal ou un port manette qu’après avoir établi un contrat typé et une configuration compatible.

## 🎚️ Mixage et modules audio facultatifs

Étude #223 sur le candidat 0b58abe et [OpenOrbis 0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) vérifié par le verrou du runtime. Aucun ajout au jeu de bibliothèques livré. Le fichier LICENSE de l’archive contient la GPL v3. Les bibliothèques de liaison restent locales. Les droits d’utilisation des codecs et de distribution de chaque composant restent à établir avant toute promotion.

| Fonction | Indice disponible | Décision |
|---|---|---|
| Sortie PCM | AudioOut et MAIN, voir #214 | Transport final à mesurer séparément |
| Décodage | Audiodec nomme AT9, MP3 et M4AAC. Six déclarations typées, structures avec champs inconnus | Vérifier les imports sans appeler le décodeur. Decode2 exclu |
| Traitement sonore | Ajm et AudiodecCpu, déclarations incomplètes | Aucune répartition CPU ou coprocesseur déduite |
| Mixage et espace | Ngs2 et Audio3d, signatures insuffisantes | Référence stéréo uniquement. Aucune spatialisation 3D annoncée |
| Encodage | At9Enc, M4aacEnc et nom de bibliothèque OpusCeltEnc | Aucun encodeur validé. OpusCeltDec ne fournit pas un contrat d’encodage |

Le [test de liaison](../toolchain/test-audiodec-link.sh) contrôle les empreintes, le refus sans Audiodec, la dépendance ELF et six imports en C et C++ Debug et Release. L’archive temporaire et les sorties sont supprimées à la fin. Aucun appel de firmware.

```bash
bash toolchain/test-audiodec-link.sh "$SDK" "$OPENORBIS_ARCHIVE"
```

### 🔄 Convertir le PCM

Inclure `<ps4-kit/pcm.h>`. Les deux fonctions prennent une source, son nombre d’échantillons, la destination et sa capacité en échantillons. Pour 256 trames stéréo, compter 512 échantillons. L’ordre des canaux et la fréquence sont conservés.

```c
#include <ps4-kit/pcm.h>

int prepare_output(const float *stereo, int16_t *output, size_t capacity)
{
    return ps4_kit_f32_to_s16(stereo, 512, output, capacity);
}
```

- `ps4_kit_s16_to_f32` divise les entiers signés natifs par 32 768. Toute valeur S16 est représentée exactement.
- `ps4_kit_f32_to_s16` accepte les flottants finis de −1 à +1 inclus. L’arrondi au plus proche éloigne les demi-pas de zéro. +1 donne 32 767 et −1 donne −32 768.

Retour 1 en cas de succès, 0 sans écriture sur entrée invalide, bloc vide, chevauchement ou capacité insuffisante. Fournir des tableaux typés, alignés et de longueurs réelles conformes aux paramètres. Compiler sans fast-math pour conserver les contrôles des valeurs non finies. Aucune allocation ni conversion de fréquence.

### 🎚️ Mixer des voix mono

```c
#include <ps4-kit/mixer.h>

int mix(const float *music, const float *effect, float *output)
{
    Ps4KitMonoVoice voices[] = {{music, 256, .6f, .6f}, {effect, 256, .25f, .8f}};
    return ps4_kit_mix_stereo(voices, 2, output, 256, 256);
}
```

Chaque voix fournit un pointeur, une longueur en trames et deux gains. Fournir des sources synchronisées à la même fréquence. Échantillons et gains finis dans [−1, 1]. Compiler sans fast-math pour préserver les contrôles flottants. Les deux derniers paramètres sont la capacité de sortie et le nombre de trames demandé. Prévoir deux floats par trame, gauche puis droite. La sortie doit être distincte des sources et des descripteurs.

Succès 1, refus 0 avant écriture. Les capacités déclarées doivent correspondre à la mémoire accessible. Une demande vide est refusée. Zéro voix produit du silence. Les sommes sont écrêtées après mixage. Aucune allocation, conversion de fréquence ou ouverture de périphérique. Les blocs incomplets sont traités jusqu’à la dernière trame.

### 📊 Témoin CPU reproductible

Le [test du mixeur public](../toolchain/test-audio-mix.c) combine quatre sources mono float32 vers deux canaux entrelacés à gains fixes, avec saturation. Silence, impulsions aux extrémités, écrêtage et 128 blocs pseudo-aléatoires déterministes donnent les mêmes valeurs numériques sur les deux voies. Aucune donnée utilisateur. Un bloc avec entrées, gains et sortie occupe 6 176 octets hors pile de calcul. À 48 kHz, 256 trames représentent 5,333 ms. Aucun retard algorithmique interbloc. Le temps de file et la latence acoustique restent inconnus.

```bash
tmp=$(mktemp -d)
clang-22 -Iruntime -std=c11 -O2 -ffp-contract=off toolchain/test-audio-mix.c -o "$tmp/auto"
clang-22 -Iruntime -std=c11 -O2 -ffp-contract=off -fno-vectorize -fno-slp-vectorize toolchain/test-audio-mix.c -o "$tmp/scalar"
for i in 1 2 3; do "$tmp/auto" && "$tmp/scalar"; done
```

WSL, Intel i5-11400H, Clang 22.1.2. Quatre lots de chauffe puis 101 lots alternés de 512 appels sur le même bloc. Plages de trois séries consécutives, temps CPU du fil en ns par bloc. Le p95 porte sur les moyennes par lot. Les tests instrumentés du contrôle général servent à la correction et sont exclus des mesures.

| Compilation | Médiane | p95 |
|---|---:|---:|
| Référence C sans contrôles | 165 | 179–180 |
| API SIMD avec contrôles | 256–258 | 281–285 |
| Référence C sans vectorisation automatique | 598–611 | 628–656 |
| API SIMD sans vectorisation automatique | 257–262 | 275–291 |

La référence utilise quatre voix fixes sans validation. L’API vérifie les échantillons avant écriture et accepte un nombre variable de voix. Les mesures comparent ces deux parcours complets. Elles ne permettent ni d’isoler le coût du SIMD ni de prédire le temps sur PS4.

### 🧪 Qualification différée

- [ ] Établir le contrat de mémoire, les états d’erreur et les droits des modules retenus avant tout appel. En leur absence, conserver la limite explicite.
- [ ] Après accord, rejouer les mêmes signaux et tailles sur la console. Mesurer temps CPU, délai de bout en bout, mémoire, sous-alimentation et écart de sortie à cadence identique.
- [ ] Pour un décodeur, utiliser un flux de test autorisé, comparer au PCM décodé de référence et corriger le décalage initial avant mesure. Pour le rendu spatial, tester séparément la position des sources. Ne pas comparer un décodage à un simple mixage.
