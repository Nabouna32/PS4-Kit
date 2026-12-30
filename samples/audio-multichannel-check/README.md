# 🔊 Sonde AudioOut PCM huit canaux

> Version : 1.0 | Dernière mise à jour : 2026-12-30 05:45 (Europe/Paris)

## 📌 Résumé

Sonde personnelle de qualification #623 : un port MAIN, PCM S16 à huit slots, 48 kHz, blocs de 256 trames. Les formats candidats ne sont pas déclarés par le SDK OpenOrbis actif. Aucun changement de comportement Kodi ni ajout au SDK exporté.

## 🔎 Origine et hypothèses

- [OrbisGL, constantes, 3f871971](https://github.com/marcussacana/OrbisGL/blob/3f871971ffdc4c32d9b6739269d780f62830ce44/OrbisGL/Constants.cs) (MIT) décrit les valeurs 2 et 6 pour S16 huit slots et 5 et 7 pour float ; [son consommateur](https://github.com/marcussacana/OrbisGL/blob/3f871971ffdc4c32d9b6739269d780f62830ce44/OrbisGL/Audio/OrbisAudioOut.cs) ouvre un port MAIN.
- [shadPS4, c8cca106](https://github.com/shadps4-emu/shadPS4/blob/c8cca1063f9f821761dde6dbda08a19781f121de/src/core/libraries/audio/audioout.h) décrit les mêmes valeurs. Une implémentation d'émulateur ne démontre ni l'acceptation ni le routage sur PS4.
- L'API est celle de l'application AudioOut existante. Le code de la sonde est original ; seuls les numéros documentés publiquement sont utilisés. Aucun code tiers repris, aucun changement de privilèges.

> [!IMPORTANT]
> Les huit indices de tampon ne sont pas encore des haut-parleurs identifiés. Ne pas annoncer 5.1/7.1, HDMI multicanal ou passthrough à partir du résultat logiciel.

## 🔧 Compilation et preuves

Construire sous garde disque dans un seul dossier de travail de sonde. `SDK` désigne le SDK actif ; `BUILD_ID` est le SHA-256 tronqué à 16 caractères de la concaténation exacte de main.c, CMakeLists.txt et sdk-manifest.json.

```bash
cmake -S samples/audio-multichannel-check -B build/audio-multichannel-host -G Ninja
cmake --build build/audio-multichannel-host
ctest --test-dir build/audio-multichannel-host --output-on-failure
cmake -S samples/audio-multichannel-check -B build/audio-multichannel-check -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_ID="$BUILD_ID" -DPROBE_FORMAT=6
cmake --build build/audio-multichannel-check
```

Qualification source `72ccd08a094040e991e65c5652043919b32f3454`, build `07c85972ea34c35a`, SDK `1813019`, LLVM 23.1.8 :

| Contrôle | Résultat |
|---|---|
| Hôte, CTest | 🟢 1/1 ; 8 slots × 2 fréquences, autres slots silencieux, amplitude bornée et refus d'index invalide |
| ELF Debug format 6 | 🟢 Liaison ; 786 472 octets ; SHA-256 `d9d26c2352672f2273962605e1dcc52dae10caedb3836a7be90d4c70154aaa3c` |
| ELF Release format 6 | 🟢 Liaison ; 763 152 octets ; SHA-256 `70496b06232d78e0bd68d87b1b36f8fcee1e277e15a73fbbf3012e2f6658d151` |
| Matériel | ⚪ Aucun PKG, transfert ou exécution |

Imports dynamiques des deux ELF : SceAudioOut, libkernel, SceLibcInternal, SceSystemService. Format 2 disponible comme choix de compilation séparé, non qualifié ; aucun essai automatique après un échec du format 6. Les objets temporaires sont retirés après inspection, aucun SDK modifié.

## 🎮 Essai PS4

- [ ] Avec accord, préparer un PKG versionné du build à vérifier. Utiliser un volume d'écoute modéré ; ne pas augmenter pour chercher un canal inaudible.
- [ ] Lancer une fois la sonde, capture klog ciblée prête. Vérifier `AUDIO8 BEGIN`, `INIT`, `OPEN` et leurs codes.
- [ ] Observer les huit séquences à deux fréquences (400 puis 80 Hz, faible niveau) ; noter pour chaque slot le haut-parleur réellement entendu ou « non distinguable ». Un téléviseur stéréo ou un downmix ne qualifie pas le routage.
- [ ] Relever `CLOSE`, `submitted=640` et `END SUBMITTED_ONLY`, puis le retour propre au menu. Arrêter en cas de blocage/erreur, ne pas provoquer de réouvertures répétées.
- [ ] Comparer les résultats au profil stéréo acquis et décider, sur preuve, du contrat réutilisable dans le Kit et de l'intégration Kodi.

Aucun flux protégé ni contenu musical externe. Le résultat `SUBMITTED_ONLY` signifie uniquement que les blocs ont été acceptés, pas que chaque canal a été reproduit.
