# 🎮 Manettes, clavier, souris et Bluetooth sur Orbis

> Version : 1.14 | Dernière mise à jour : 2027-01-02 08:46 (Europe/Paris)

## 📌 Résumé

Le Kit fournit des helpers de relevés clavier et manette ainsi qu’un composant de saisie système IME. Les tests hôtes simulent les événements ; connexion de périphériques USB/Bluetooth et dialogues natifs sont qualifiés séparément.

## 🔍 Ce que les sources établissent

Sony documente les réglages du [clavier](https://manuals.playstation.net/document/fr/ps4/settings/keyboard.html) et de la [souris](https://manuals.playstation.net/document/fr/ps4/settings/mouse.html) en USB et Bluetooth. Le [couplage](https://manuals.playstation.net/document/fr/ps4/settings/bluetooth.html) appartient au système. Une détection dans les réglages ne garantit pas la compatibilité.

| Entrée | Preuve dans OpenOrbis 0.5.4 | Décision |
|---|---|---|
| Clavier USB | Exemple samples/keyboard, types et appels de lecture | Lier en option et tester sur cible |
| Clavier Bluetooth | Réglage système, transport non identifié par le relevé | Comparer au clavier USB déjà connecté, aucune déduction à partir du code de touche |
| Souris USB et Bluetooth | Mouse.h incomplet ; signatures candidates corroborées par sources publiques indépendantes | [Sonde applicative](../samples/mouse-check/README.md) liée D/R via `PS4Kit::Mouse` candidat, matériel ⚪ ; aucun contrôle Bluetooth ni droits modifiés. |
| HID Bluetooth direct | BluetoothHid.h donne un prototype sans données de sortie exploitables | Aucun contrôle de la radio ou de l’appairage |
| Manette | Pad possède sa propre interface | Vérifier le lien simultané, puis la coexistence réelle |

## 🔧 Intégration expérimentale

Après `find_package(PS4Kit CONFIG REQUIRED)`, utiliser `target_link_libraries(app PRIVATE PS4Kit::Keyboard)` ou `-lSceKeyboard -lSceSysmodule -lSceUserService`. L’export vérifie l’empreinte de la bibliothèque de liaison de l’archive verrouillée. Les cinq références et les tailles sont contrôlées dans [le témoin](../toolchain/test-keyboard.c). La liaison atteste les types déclarés, sans prouver le comportement du système.

Utiliser `<orbis/Keyboard.h>` pour les déclarations natives et `<ps4-kit/keyboard.h>` pour comparer deux relevés. L’application doit gérer module, utilisateur, ouverture, lecture et fermeture. Ne pas traiter une erreur native comme un relevé vide. Initialiser un état par périphérique à zéro.

```c
Ps4KitKeys state = {0};
Ps4KitKeyChanges changes;
/* Après lecture réussie dans OrbisKeyboardData sample */
if (!ps4_kit_update_keys(&state, &changes, 1, sample.keycodes, sample.nkeys,
                         sample.mods, sample.locks))
    return -1;
```

Conserver state entre les lectures. En perte de focus ou déconnexion, appeler `ps4_kit_update_keys(&state, &changes, 0, NULL, 0, 0, 0)` pour relâcher les touches une seule fois. Repartir avec un relevé neuf après reprise. Une taille hors de 0 à 32 est refusée pour une lecture active. Les codes nuls et doublons sont ignorés. Les modificateurs et verrouillages sont distincts des caractères. Ne pas imposer de table QWERTY pour les dispositions locales. L’exemple amont utilise sceKeyboardGetKey2Char avec un paramètre dont la sémantique complète reste à vérifier.

## 🎮 Relevés par manette et zones mortes · #625

Le contrat C/C++ `<ps4-kit/pad.h>` est indépendant du moteur consommateur et ne fait aucun appel natif. Il doit être utilisé avec les relevés réussis provenant de l'API Pad ; une erreur de lecture ne signifie pas une déconnexion.

- Initialiser une instance `Ps4KitPadSnapshot` à zéro par manette et contexte utilisateur.
- Transmettre boutons, les quatre axes bruts (X/Y gauche puis X/Y droite), et un temps monotone fourni par l'application à `ps4_kit_pad_update`. Relevé plus ancien et paramètres invalides : refus sans modification. Un timestamp égal est autorisé.
- Transmettre `active=0` sans axes en cas de perte de contexte établie : relâchement des boutons et événement de déconnexion une seule fois. Les axes ne sont significatifs que lorsque l'état est actif. Une nouvelle connexion redonne les fronts des touches réellement tenues.
- `ps4_kit_pad_axis` normalise un axe 0..255 vers −32767..32767. Centre et zone morte sont choisis/calibrés par le consommateur ; ni inversion imposée ni deadzone cachée.

```c
Ps4KitPadSnapshot state = {0};
Ps4KitPadChanges changes;
uint8_t axes[4] = {128, 128, 128, 128};
int16_t x;
if (ps4_kit_pad_update(&state, &changes, 1, 0, axes, 1))
    ps4_kit_pad_axis(state.axes[0], 128, 8, &x);
/* Sur déconnexion confirmée, produire les relâchements avant de retirer l'entrée. */
ps4_kit_pad_update(&state, &changes, 0, 0, NULL, 2);
```

🟢 Source `e3482e2c` : tests hôtes C/C++ sous ASan/UBSan, fronts, deux manettes indépendantes, déconnexion/reconnexion et 195 072 évaluations d'axes (254 centres × 3 zones mortes × 256 valeurs). Liaison Orbis C/C++ Debug/Release avec le SDK actif et l'en-tête candidat séparé : PASS. Recettes d'export et de contrôle enrichies ; nouvel export actif et adoption Kodi non réalisés.

⚪ Le comportement de la manette physique, la vibration, les capteurs, l'appairage et les événements spécifiques à Kodi restent à qualifier séparément. Ne pas faire de correspondance avec une touche ou un utilisateur sans l'interface native et le contexte appropriés.

## 🎮 Pavé tactile et mouvement · #217

La [sonde Pad standard](../samples/pad-status-check/README.md) distingue clic tactile, contacts bornés et champs de mouvement finis. Hôte ASan/UBSan et ELF D/R validés ; ⚪ données physiques non observées. Aucune activation de capteurs ou modification de réglage.

Le contrat générique `<ps4-kit/pad_sensors.h>` partage désormais la validation de la sonde avec toutes les applications C/C++ : `ps4_kit_touch_status` distingue explicitement contact invalide, bornes indisponibles et relevé valide (0 à 2 contacts). Les identifiants sont opaques ; aucune position ou geste n’est inventé. `ps4_kit_motion_status` distingue vecteur invalide (−1), fini nul (0) et fini non nul (1), même avec fast-math. Le consommateur choisit le traitement et appelle ces fonctions uniquement après lecture native réussie. Hôte C11/C++17 ASan/UBSan, avec et sans fast-math : 🟢 ; sonde réutilisant le contrat liée Debug/Release avec le SDK actif et cet en-tête candidat : 🟢. L’export actif 34ef602 contient le contrat (2 947 fichiers vérifiés). La [sonde](../samples/pad-status-check/README.md) compilée normalement contre cet export est liée D/R : 🟢. Les observations matérielles restent ⚪.

### 🎮 Amplitude et fenêtre de vibration

Le nouvel en-tête public <ps4-kit/pad_haptics.h> fournit ps4_kit_haptic_amplitude (conversion 8 bits, saturation des nombres finis, NaN/Inf refusés sans modifier la sortie) et ps4_kit_haptic_window (active, expirée ou horloge en recul). L’application décide de sa durée et de la neutralisation ; ce contrat ne lit ni ne pilote la manette et n’atteste aucun moteur physique. Hôte C11/C++17 ASan/UBSan avec et sans fast-math : 🟢. Quatre liaisons Orbis D/R du candidat, SDK 34ef602 et en-tête isolé : 🟢. Export 368109b : 🟢 (2 948 fichiers, 19 archives Mesa, manifeste ed6ed04e3ed6ec98acf866ccb0e7e2abbc27dfc99d31aa6f41feaba0f57b84d4). Check SDK complet D/R réussi, 2 947 fichiers et dates antérieurs conservés : seul cet en-tête ajouté. Kodi #1019 a réellement réutilisé les dix archives d’extensions et leurs marqueurs sans travail Ninja lors de la transition, puis lié son ELF Debug. L’adoption de la politique de vibration reste distincte ; essai réel ⚪. Voir #685 et #217.

## ⌨️ Dialogue de saisie système · #619

`<ps4-kit/ime.hpp>` fournit le composant C++ `ps4kit::ime::Dialog` pour ouvrir un clavier virtuel système dans une application Orbis. Il n'est pas le pilote du clavier USB/Bluetooth et ne remplace pas les entrées masquées ou temporisées du consommateur.

- Après `find_package(PS4Kit CONFIG REQUIRED)`, utiliser `target_link_libraries(app PRIVATE PS4Kit::Ime)`. Cette cible exportée centralise C++17 et les liens `SceImeDialog`, `SceCommonDialog`, `SceSysmodule`, `SceUserService` ; préparer un utilisateur actif via l’interface applicative.
- Sur le thread UI, conserver **une seule instance statique par processus** pour que les buffers survivent même à une terminaison non confirmée. Fournir l'appel de rendu/polling (sans bloquer la boucle de façon indéfinie) et un callback de validation. Le composant traite des unités UTF-16 ; la traduction depuis/vers UTF-8 appartient au consommateur.
- `Outcome::accepted` signifie texte retourné et accepté par le callback ; `cancelled` laisse la valeur du consommateur inchangée. `unavailable` permet au consommateur de proposer son clavier avant ouverture. `failed` doit rester visible : ne pas réouvrir si la terminaison a échoué.
- Garde de 500 ms après fermeture, observée suffisante sur le scénario 01.02 ; ce n'est pas une garantie de délai minimal ni de toutes les langues et fonctions de la saisie.

```cpp
#include <ps4-kit/ime.hpp>

// UI thread, user service initialized; pump returns false on cancellation/shutdown.
// commit copies the accepted UTF-16 text without logging it.
static ps4kit::ime::Dialog dialog;
auto result = dialog.show(user, u"Café", u"Texte", pump, commit);
```

🟢 [Sonde IME 01.02](a-tester.md#-ime-619) : édition accentuée et annulation confirmées sur PS4 par Benjamin ; revue #620, huit résultats hôtes sous ASan/UBSan et liens Orbis D/R du composant. 🟢 Le consommateur CMake `samples/ime-edit` utilise la cible exportée ; liens Debug/Release contrôlés avec le metadata candidat et le SDK 1813019, quatre bibliothèques nécessaires présentes. 🟢 En-tête et cible disponibles dans le SDK actif 958be85, consommés par Kodi. Les parcours Kodi autres que le test utilisateur attribué à 01.06, notamment météo et masquage natif, restent à qualifier. Ne pas publier de texte saisi.

### 🔢 Options typées du dialogue · #1052

L'appel existant demeure identique. Un dernier argument facultatif
`ps4kit::ime::Options` sélectionne exclusivement les types déclarés
dans l'en-tête Orbis (`Text`, `BasicLatin`, `Url`, `Mail`, `Number`),
le libellé (`Default`, `Send`, `Search`, `Go`) et la longueur maximale
de 1 à 2048 unités UTF-16 (terminateur exclu).

```cpp
using namespace ps4kit::ime;
auto result = dialog.show(user, u"https://", u"Adresse", pump, commit,
                          Options{InputType::Url, EnterLabel::Go, 256});
```

Le contrat vérifie les valeurs et la longueur avant l'ouverture,
transmet les constantes natives déclarées, puis refuse un retour
dépassant la limite avant d'appeler `commit`. La durée de garde de
fermeture, la quarantaine en cas d'échec natif et la valeur par défaut
restent inchangées. Aucun texte n'est journalisé par le Kit. Le mode
Number n'est **pas** qualifié pour les nombres signés ou décimaux
sur console : conserver la saisie texte pour ces champs tant que
l'[essai dédié](../samples/ime-options-check/README.md) n'a pas été
effectué. 🟢 Doubles hôte ASan/UBSan et liens Orbis D/R ; matériel ⚪.

## 🖱️ Cible souris candidate · #649

L’export actif 958be85 expose `<ps4-kit/mouse.h>` et `PS4Kit::Mouse`, qui centralise `SceMouse`, `SceSysmodule`, `SceUserService`. Le sample [mouse-check](../samples/mouse-check/README.md) la consomme sans chemin vers les sources du Kit. L’ancienne référence 1813019 ne contenait pas cette cible. Les signatures et la fermeture restent à vérifier en réel avant l’intégration Kodi.

### Transitions génériques de souris · #663

Le nouvel en-tête public `<ps4-kit/mouse_events.h>` étend le relevé existant sans modifier `mouse.h` (#665). `Ps4KitMouseSnapshot` conserve un état par périphérique/contexte et `ps4_kit_mouse_update` produit fronts pressé/relâché, deltas signés des deux axes et molettes, connexion/déconnexion. Le numéro de séquence strictement croissant est attribué par le consommateur ; le champ natif timestamp n’est pas interprété. Un relevé vide ou une erreur de lecture ne provoque aucune déconnexion implicite. Les valeurs d’un relevé déconnecté sont ignorées et les boutons sont relâchés une seule fois ; un relevé invalide ou dupliqué laisse état et résultat inchangés. Aucun mapping des boutons ou déplacement écran imposé. La sonde existante compte les fronts observés sans ajouter de contrôle HID/radio.

Ce contrat est testé sur hôte indépendamment du comportement réel de la souris. L’ABI native reste candidate et aucun fonctionnement matériel ni intégration Kodi n’est revendiqué. Tests à mener avec la sonde #213, puis consommation Kodi après qualification.

#700 prépare les phases manuelles de la sonde pour déterminer les bits
des boutons et les signes des axes/molettes avant tout mapping Kodi.
Agrégats uniquement, Hôte C/C++ et liens Orbis D/R réussis avec SDK 368109b ;
[scénario et preuves](../samples/mouse-check/README.md#-scénario-matériel-à-autoriser).
Aucun ABI promu ou test console.

## 🧪 Essai à autoriser dans #213

- [ ] Utiliser un clavier déjà configuré, d’abord USB puis Bluetooth si disponible. Conserver la manette active. Vérifier ouverture, touches simultanées et relâchement sur un écran dédié.
- [ ] Comparer les dispositions disponibles sur une chaîne synthétique, les modificateurs et le verrouillage. Aucun enregistrement de frappe, nom, adresse ou identifiant.
- [ ] Vérifier perte de focus, retrait, retour et manette toujours opérationnelle. Relever uniquement les étapes, compteurs et erreurs.
- [ ] Pour la souris, utiliser uniquement le [candidat de sonde](../samples/mouse-check/README.md) après coordination. Vérifier mouvement, boutons, défilement et fermeture, puis reconnexion par transport. Le candidat ne démontre aucun accès matériel avant cet essai.

Les casques et les routes audio sont suivis séparément dans #214.
