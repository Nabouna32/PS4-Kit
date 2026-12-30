# 🖱️ Souris applicative Orbis — sonde candidate

> Version : 1.2 | Dernière mise à jour : 2026-12-30 17:32 (Europe/Paris)

## 📌 Résumé

Sonde personnelle originale, lecture seule et bornée, #213. Elle n'enregistre aucun événement individuel, ne modifie ni appairage Bluetooth, ni réglage système, ni identité utilisateur. L'API Mouse est distincte de Pad, Keyboard et BluetoothHid. Aucun eboot/PKG ni test réel effectué pour cette version.

## 🔎 Contrat candidat et provenance

| Source | Fait retenu |
|---|---|
| [OpenOrbis 0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/v0.5.4/include/orbis/Mouse.h) | Stubs Mouse présents ; prototypes incomplets, pas de preuve de signature. |
| [OrbisGL MIT](https://github.com/marcussacana/OrbisGL/blob/3f871971ffdc4c32d9b6739269d780f62830ce44/OrbisGL/Input/OrbisMouse.cs) | Lecture par lots, offsets du relevé 40 octets, appel init/open/read. Ferme sans argument : divergence à vérifier. |
| [rapp BSD-2-Clause](https://github.com/RudjiGames/rapp/blob/cc546d8777b77f103abe51f4a39286ea1e9d590c/src/entry_ps4.cpp) | Appel applicatif init/open/read avec utilisateur et port standard. |
| [shadPS4 GPL-2.0-or-later](https://github.com/shadps4-emu/shadPS4/blob/c8cca1063f9f821761dde6dbda08a19781f121de/src/core/libraries/mouse/mouse.h) | Mêmes offsets et close(handle), handle non négatif selon son implémentation. Ce n'est pas une preuve matérielle. |

Le [candidat typé](../../runtime/ps4-kit/mouse.h) est écrit pour le Kit, sans reprise de code tiers. Le champ connexion est lu sur son premier octet ; les trois octets suivants ne sont pas interprétés. `sceMouseClose(handle)` reste candidat tant que le test réel n'a pas confirmé la fermeture. Seuls init/open/read/close et les modules/services publics sont utilisés. Aucune fonction de privilège, radio ou connexion de port.

## 🧪 Qualification hors console

- 🟢 Hôte : C11/C++20, ASan/UBSan, offsets et taille, lot vide distinct d'une déconnexion, erreurs/count invalides et champs d'un appareil déconnecté ignorés.
- 🟢 Cible : CMake Debug/Release, SDK 1813019 et LLVM 23.1.8, ELF 792 328/763 288 octets, imports init/open/read/close observés. Les exécutables ne sont pas lancés. En-tête candidat non exporté dans le SDK 1813019 de cet essai historique.
- 🟢 #649 : le sample utilise désormais `find_package(PS4Kit CONFIG REQUIRED)` et `PS4Kit::Mouse` (SceMouse, SceSysmodule, SceUserService). Métadonnées générées et 20 en-têtes publics dans une fixture temporaire, validation Debug/Release avec le SDK actif et **aucun include source local** ; ELF 792 360/763 288 octets, trois bibliothèques et quatre fonctions Mouse vérifiées, aucun eboot. Le sample requérait donc le prochain export après 1813019. Celui-ci est désormais disponible depuis 958be85. Les signatures restent candidates. Release désactive le journal : utiliser Debug pour l’essai.

- 🟢 #700 : mesures par phase utilisant le vrai contrat `mouse_events.h`, C11/C++20 ASan/UBSan, maintien à cheval sur deux phases, boutons multi-bits, signes extrêmes, relâchement et déconnexion. SDK actif 368109b, LLVM 23.1.8 : Debug 795 248 octets SHA-256 `c7b757833ee6fa58fbbae75f6024051417bd66882193dcd5d588b118ea824217` ; Release 763 320 octets `5ebf8ee320bcd4fe558662d31c77020f70cf7d41bb200787d522f1b8d491edbf`. Quatre imports init/open/read/close, aucun eboot ni PKG, temporaires retirés. Signatures toujours candidates.

## 🎮 Scénario matériel à autoriser

- [ ] Appareil USB déjà configuré : préparer le PKG uniquement après coordination. Démarrer klog, lancer la sonde, rester immobile et suivre les marqueurs `phase-begin`. Les huit phases durent environ six secondes chacune (60 polls de 100 ms) ; la durée réelle dépend de la lecture native. Attendre la fin avant toute autre action.
- [ ] Pendant chaque phase, effectuer **un seul geste** puis relâcher avant le marqueur suivant.

| Phase | Geste |
|---|---|
| neutral | Ne rien toucher |
| move-right | Déplacer uniquement à droite |
| move-down | Déplacer uniquement vers le bas |
| left-click | Cliquer gauche puis relâcher |
| right-click | Cliquer droite puis relâcher |
| middle-click | Cliquer la molette puis relâcher |
| wheel-up | Tourner la molette vers le haut |
| wheel-down | Tourner la molette vers le bas |

- [ ] Relever `module/user/init/open rc=0` puis les huit agrégats. Comparer les bits `press/release` par bouton, avec `held_before/held_after` à zéro pour un clic isolé ; une phase mélangée ou sans front utilisable reste non concluante. `press_events/release_events` sont des nombres de relevés avec fronts, non des nombres de boutons. Les signes ` x/y/wheel/tilt ` : 0 = absent, 1 = négatif, 2 = positif, 3 = les deux. Aucun signe, bit ou disposition n’est prédéfini. `connected/disconnected` par phase comptent les transitions, le rapport final compte les relevés ; `empty` seul n'indique ni connexion ni déconnexion.
- [ ] Noter `close rc=0` et `end rc=0`, retour menu normal ; une phase interrompue (`phase-aborted`) ne constitue pas un résultat utilisable. Aucune coordonnée individuelle, magnitude, nom ni code utilisateur.
- [ ] Si un code d'erreur, `invalid-read`, fermeture non confirmée ou aucune observation de gestes, arrêter et consigner le code. Ne pas essayer un module privé ou un autre droit.
- [ ] Répéter séparément avec un appareil Bluetooth déjà associé si disponible ; aucun appairage automatique et aucune déduction du transport à partir des données. Reconnexion et coexistence avec Pad à tester séparément.

⚪ Aucun résultat matériel revendiqué pour l'instant. Après preuve des signatures, qualifier l'export public puis l’intégration Kodi via son système d'événements natif.
