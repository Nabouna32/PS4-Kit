# 🎮 Sonde tactile et mouvement Pad (#217)

> Version : 1.2 | Dernière mise à jour : 2026-12-30 14:41 (Europe/Paris)

## 📌 Résumé

Lire l'état du contrôleur standard de l'utilisateur actif pendant 150 relevés espacés de 100 ms. Vérifier si le pavé tactile et les champs de mouvement sont effectivement fournis. Contrairement au clic logique déjà mappé dans Kodi, la position du doigt et les capteurs nécessitent leur propre qualification. Ni appairage, ni vibration, ni changement de lumière, ni activation de capteur ou autre modification de réglage.

## 🔎 Contrat et limites

Le SDK actif contient les types OpenOrbis 0.5.4 `OrbisPadData` (120 octets), `OrbisPadInformation` (28 octets), `OrbisPadTouchData` et les prototypes typés `scePadGetControllerInformation` et `scePadReadState`. Voir [Pad.h](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/Pad.h) et [types Pad](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/_types/pad.h). Les assertions d'ABI du témoin portent sur les en-têtes **du SDK 1813019** et non sur la branche distante mutable.

| Observation | Critère candidat |
|---|---|
| Résolution tactile | Champs non nuls, retour natif réussi, garde intacte |
| Contacts | 0 à 2, identifiants distincts ; coordonnées dans les bornes rapportées |
| Clic tactile | Comptage du bit natif séparé des contacts |
| Quaternion, vélocité, accélération | Composantes binaires32 finies ; zéro/non-zéro comptés, sans unités ni interprétation |
| Déconnexion | Compte distinct ; aucun résultat de champs déconnectés utilisé |

Le contrôle logiciel ne garantit ni l'orientation, ni les unités, ni la signification des valeurs ; zéro n'est pas une preuve d'absence de capteur. La résolution n'est pas supposée égale à celle d'un modèle commercial. Une information indisponible donne des contacts « no-bounds » plutôt que valides. Une garde de 64 octets détecte certains écarts d'écriture sur les structures candidates ; elle ne constitue pas une protection complète contre une ABI erronée.

Rapport agrégé : aucune coordonnée, identité, valeur de capteur, frappe ou identifiant de manette publié. Le handle est fermé à la fin, y compris si un relevé échoue. La sonde ne se connecte à aucun service réseau.

## 🧪 Vérifications locales

SDK actif `1813019`, LLVM 23.1.8, ID du source et CMake concaténés `d26169a24221ecb2`. Sous garde disque, compiler dans un répertoire temporaire :

```bash
clang -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Iruntime samples/pad-status-check/main.c -o "$B/pad-host"
"$B/pad-host"
cmake -S samples/pad-status-check -B "$B/debug" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_ID=d26169a24221ecb2
cmake --build "$B/debug"
```

| Contrôle | Résultat |
|---|---|
| Hôte ASan/UBSan | 🟢 Contacts 0/1/2, bornes, doublon, sans résolution, vecteurs finis/NaN/Inf/zéro et garde corrompue |
| ELF Debug | 🟢 790 136 octets ; SHA-256 `8a57166a94e5af5d416bf932f79aca958fdd8792e24a3902cf5e3622363d9330` |
| ELF Release | 🟢 763 360 octets ; SHA-256 `c5462c5612a0b53c61156cb160540ec1ec8078c7a11c2634f71de49f5d3ade3e` |
| Matériel | ⚪ Aucun PKG, transfert ou exécution |

Les deux ELF importent les cinq fonctions Pad (`Init`, `Open`, `GetControllerInformation`, `ReadState`, `Close`) et deux fonctions UserService (`Initialize`, `GetInitialUser`). Aucun appel d'activation de capteurs, radio, batterie, vibration ou lumière. Release ne trace pas, employer Debug pour le relevé matériel.

## 🧪 Qualification du contrat exporté (34ef602)

Le contrat [pad_sensors.h](../../runtime/ps4-kit/pad_sensors.h) est disponible dans le SDK actif 34ef602, manifeste `5d5361b3dd115c96016adbfdf65642831a09117653ecd08b145817805b104b42`. Source C, CMake et en-tête concaténés : ID `a7f495b8f2a51883`. Les preuves historiques ci-dessus ne sont pas modifiées.

| Contrôle | Résultat actuel |
|---|---|
| Hôte C11/C++17 ASan/UBSan | 🟢 Avec et sans fast-math, contacts et valeurs non finies |
| ELF Debug | 🟢 790 248 octets, SHA-256 `6407a72bb5004b16d8a387da72d9be659b8ec98e4fce9339972f147af926cc5b` |
| ELF Release | 🟢 763 360 octets, SHA-256 `dafaad556343ab19014a98152fc842694e68e0257aa0289830a3284382df503d` |
| Matériel | ⚪ Aucun PKG, transfert ou exécution |

Compiler selon la commande ci-dessus en remplaçant le BUILD_ID par celui des sources courantes ; aucun chemin d’en-tête local supplémentaire pour les compilations Orbis.

## 🎮 Procédure console

- [ ] Préparer le candidat Debug versionné, coordonner le lancement avec Benjamin, manette déjà associée ; klog ciblé avant lancement.
- [ ] Attendre `PAD217 BEGIN`, ouverture et informations ; rester immobile, glisser un doigt, deux doigts, cliquer une fois, puis incliner doucement la manette pendant les 15 secondes nominales. Pas de connexion ou déconnexion forcée de la manette active. Noter le type de liaison réel.
- [ ] Vérifier compteurs `touch`, `motion`, fermeture et `END`. Si lecture native ou garde échoue, interrompre et conserver le code. Comparer les compteurs lors de gestes volontaires distincts en répétant uniquement si nécessaire, sans déduire une unité/axe de la seule présence de valeurs finies.
- [ ] Renseigner la [grille permanente](../../docs/a-tester.md), distinguer pavé tactile et clic, mouvement et orientation ; enrichir le contrat générique puis le consommateur Kodi uniquement après preuve.
