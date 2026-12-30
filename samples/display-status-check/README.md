# 📺 Sonde de résolution VideoOut

> Version : 1.0 | Dernière mise à jour : 2026-12-30 06:09 (Europe/Paris)

## 📌 Résumé

Sonde personnelle #629 : ouvrir un seul port VideoOut MAIN appartenant à l'application, lire `sceVideoOutGetResolutionStatus`, puis fermer. Pas d'enregistrement de buffer, de flip, de changement de mode, de HDCP, de HDR ni de privilège.

## 🔎 Interprétation

Les en-têtes OpenOrbis actifs déclarent la structure de 48 octets et le champ refreshRate à l'octet 16. La sonde relève dimensions et sous-zone rapportées, puis cadence et indicateurs bruts, sans leur attribuer une unité ou une signification non qualifiée.

La [sortie 4K de la PS4 Pro](https://www.playstation.com/fr-fr/support/hardware/ps4-pro-4k-and-hdr-guide/) et les [réglages HDR](https://www.playstation.com/fr-fr/support/hardware/ps4-how-to-enable-hdr/) sont distincts du décodage vidéo ; la [liste officielle de formats](https://www.playstation.com/en-gb/support/hardware/play-video-music-discs-usb-drives/) mentionne AVC jusqu'au niveau 5.2 sur Pro pour certaines entrées. Ces sources ne donnent pas un contrat HEVC applicatif. Une dimension rapportée ne prouve ni le mode de présentation du lecteur, ni le transfert HDR, ni la résolution effectivement reçue par le téléviseur.

## 🔧 Compilation et vérifications

Sous garde disque, `BUILD_ID` est le SHA-256 tronqué à 16 caractères de la concaténation exacte de main.c, CMakeLists.txt et sdk-manifest.json. `SDK` désigne le SDK actif.

```bash
cmake -S samples/display-status-check -B build/display-status-host -G Ninja
cmake --build build/display-status-host
ctest --test-dir build/display-status-host --output-on-failure
cmake -S samples/display-status-check -B build/display-status-check -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_ID="$BUILD_ID"
cmake --build build/display-status-check
```

Source `e0c7ba80df198f2f5d0e2d1cfb448f72cf897d19`, ID `b43f5a2063f775b9`, SDK `1813019`, LLVM 23.1.8 :

| Contrôle | Résultat |
|---|---|
| CTest hôte | 🟢 1/1, six cas de dimensions nulles/présentes |
| ELF Debug | 🟢 786 024 octets ; SHA-256 `5702143b3785679919d1db0bb391eae963d1670418f0d3dd22d84c2bfefc4dd7` |
| ELF Release | 🟢 763 096 octets ; SHA-256 `2936e2b564a70ba4963abc03e284edadf3b79f906c276d1370950b80cba872c9` |
| Matériel | ⚪ Aucun PKG, transfert ou exécution |

Les deux ELF importent les trois fonctions typées VideoOut Open, GetResolutionStatus et Close ; pas de fonction de configuration de mode, contrôle HDCP ou enregistrement de buffer. Aucun SDK actif modifié.

## 🎮 Essai réel

- [ ] Console disponible et utilisateur prêt ; préparer un PKG versionné, klog ciblé avant lancement.
- [ ] Observer le modèle de console, le réglage de résolution système et, si accessible, les informations de signal du téléviseur. Ne pas modifier le réglage automatiquement.
- [ ] Exécuter une fois la sonde ; vérifier `DISPLAY BEGIN`, `OPEN`, `STATUS`, `SIZE`, `RAW`, `CLOSE`, `END REPORTED_ONLY`. En cas de retour négatif ou de dimensions nulles, noter le code et arrêter le scénario sans réessai automatique.
- [ ] Comparer les dimensions rapportées au signal écran, garder la valeur de cadence brute tant que l'unité n'est pas établie. Ne pas déduire le HDR des flags.
- [ ] Une fois qualifiée, envisager une lecture du même statut depuis le propriétaire VideoOut existant dans les applications ; ne pas ouvrir un deuxième port concurrent dans Kodi.

Pas de lecture de média ni de manipulation des protections.
