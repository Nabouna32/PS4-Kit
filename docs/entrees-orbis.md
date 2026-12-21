# ⌨️ Clavier, souris et Bluetooth sur Orbis

> Version : 1.0 | Dernière mise à jour : 2026-12-21 09:51 (Europe/Paris)

## 📌 Résumé

Le kit propose une liaison clavier expérimentale optionnelle et une comparaison de relevés. Les tests hôtes simulent les touches. Aucune connexion USB ou Bluetooth n’a été testée dans ce lot. La manette reste indépendante.

## 🔍 Ce que les sources établissent

Sony documente les réglages du [clavier](https://manuals.playstation.net/document/fr/ps4/settings/keyboard.html) et de la [souris](https://manuals.playstation.net/document/fr/ps4/settings/mouse.html) en USB et Bluetooth. Le [couplage](https://manuals.playstation.net/document/fr/ps4/settings/bluetooth.html) appartient au système. Une détection dans les réglages ne garantit pas la compatibilité.

| Entrée | Preuve dans OpenOrbis 0.5.4 | Décision |
|---|---|---|
| Clavier USB | Exemple samples/keyboard, types et appels de lecture | Lier en option et tester sur cible |
| Clavier Bluetooth | Réglage système, transport non identifié par le relevé | Comparer au clavier USB déjà connecté, aucune déduction à partir du code de touche |
| Souris USB et Bluetooth | Mouse.h sans paramètres fiables pour les lectures | Réserver la liaison jusqu’à obtention du contrat, des capacités et des codes de retour |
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

## 🧪 Essai à autoriser dans #213

- [ ] Utiliser un clavier déjà configuré, d’abord USB puis Bluetooth si disponible. Conserver la manette active. Vérifier ouverture, touches simultanées et relâchement sur un écran dédié.
- [ ] Comparer les dispositions disponibles sur une chaîne synthétique, les modificateurs et le verrouillage. Aucun enregistrement de frappe, nom, adresse ou identifiant.
- [ ] Vérifier perte de focus, retrait, retour et manette toujours opérationnelle. Relever uniquement les étapes, compteurs et erreurs.
- [ ] Pour la souris, attendre des signatures établies avant tout appel. Vérifier ensuite mouvement, boutons, défilement et reconnexion par transport.

Les casques et les routes audio sont suivis séparément dans #214.
