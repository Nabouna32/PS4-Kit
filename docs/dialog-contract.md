# 🔬 Simuler la saisie Unicode et la fermeture des dialogues (#218)

> Version : 1.0 | Dernière mise à jour : 2026-12-21 19:19 (Europe/Paris)

## 📌 Résumé
Focus exclusif jusqu’à confirmation de fermeture. Distinguer annulation et chaîne vide. Refuser les réouvertures, réponses doubles, octets impairs, substituts isolés et NUL interne. La limite fictive de huit unités UTF-16 accepte quatre caractères hors BMP. Aucun texte saisi dans les journaux.

## 🧪 Vérification
Lancer `python3 -B toolchain/test-dialog-contract.py`. Scénario synthétique sur hôte, sans console ni compte.

## 🧭 Limites du SDK
Keyboard est lié. Ime et ImeDialog concernent la saisie, CommonDialog le cycle commun, MsgDialog et ErrorDialog les messages. ConvertKeycode ne garantit aucune disposition. Ces en-têtes sans bibliothèques dédiées dans l’export ne suffisent pas à publier une API. TextToSpeech reste indisponible. Vérifier les langues, le rendu bidirectionnel, les limites avec terminateur et la restitution du focus avant intégration.
