# 🖱️ Souris applicative Orbis — sonde candidate

> Version : 1.1 | Dernière mise à jour : 2026-12-30 08:13 (Europe/Paris)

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
- 🟢 Cible : CMake Debug/Release, SDK 1813019 et LLVM 23.1.8, ELF 792 328/763 288 octets, imports init/open/read/close observés. Les exécutables ne sont pas lancés. En-tête candidat non exporté dans le SDK actif.
- 🟢 #649 : le sample utilise désormais `find_package(PS4Kit CONFIG REQUIRED)` et `PS4Kit::Mouse` (SceMouse, SceSysmodule, SceUserService). Métadonnées générées et 20 en-têtes publics dans une fixture temporaire, validation Debug/Release avec le SDK actif et **aucun include source local** ; ELF 792 360/763 288 octets, trois bibliothèques et quatre fonctions Mouse vérifiées, aucun eboot. Le sample requiert donc le **prochain export Kit** ; ne pas supposer que la cible existe déjà dans 1813019. Les signatures restent candidates. Release désactive le journal : utiliser Debug pour l’essai.

## 🎮 Scénario matériel à autoriser

- [ ] Appareil USB déjà configuré : préparer le PKG uniquement après coordination. Démarrer klog, lancer la sonde, déplacer la souris, cliquer gauche/droite/milieu et utiliser la molette pendant les 25 s. Attendre le retour au menu.
- [ ] Relever `MOUSE213 module/user/init/open rc=0`, puis rapport de lot avec `connected>0`, mouvement, boutons et molette cohérents avec les gestes. `empty` seul n'indique ni connexion ni déconnexion. `close rc=0`, `end rc=0`. Aucune coordonnée individuelle, nom, saisie ni code utilisateur.
- [ ] Si un code d'erreur, `invalid-read`, fermeture non confirmée ou aucune observation de gestes, arrêter et consigner le code. Ne pas essayer un module privé ou un autre droit.
- [ ] Répéter séparément avec un appareil Bluetooth déjà associé si disponible ; aucun appairage automatique et aucune déduction du transport à partir des données. Reconnexion et coexistence avec Pad à tester séparément.

⚪ Aucun résultat matériel revendiqué pour l'instant. Après preuve des signatures, qualifier l'export public puis l’intégration Kodi via son système d'événements natif.
