# 🧪 Sonde de module applicatif empaqueté

> Version : 0.1 | Dernière mise à jour : 2026-12-30 02:05 (Europe/Paris)

## 📌 Objectif
Première étape de #573 / #616 : vérifier un module original faisant uniquement un calcul, installé **dans le propre PKG de cette sonde**. Aucun chargement de fichier téléchargé, aucune opération privilégiée, aucun contournement de protections. Le chargement depuis une extension Kodi installée reste une autre qualification.

Le consommateur utilise l'interface déclarée dans libkernel, un chemin fixe dans le PKG, un symbole C et un résultat attendu. Le module original est compilé comme objet ; ce n'est pas encore un PRX. Ne pas empaqueter le consommateur seul ni le présenter comme une sonde complète.

## 🔧 Compilation et obstacles
Export SDK 1813019 et LLVM 23.1.8 : compilation du consommateur et de l'objet via CMake/Ninja Debug réussies (3 étapes, ELF 785288 octets, SHA-256 `7e78b7a88cefa19b6bdb90b5465337fd2432b98e1c94f16d96cebd0e3592e84c`).

Le pilote SDK refuse le mode bibliothèque partagée, et son ancre de mode exige `ps4_kit_debug_runtime`. Le CRT de bibliothèque n'est pas exporté. Comparaison avec [le CRT public OpenOrbis v0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/b458dfd9d2f5c40aa249b127c9b9b4488afdc686/src/crt/crtlib.c), SHA-256 `f61b856cb9ec85c740e9b57acb3b5a39a1713aa61caee9444d9fb8c38e4e01bb` : compilation de l'objet CRT réussie, liaison de bibliothèque refusée pour symbole de runtime Kit non défini. Aucune conversion PRX ni PKG produite. Ne pas remplacer l'ancre par un faux symbole ou neutraliser un contrôle. Il faut un mode de construction et un runtime de module explicitement qualifiés, distincts du runtime de l'exécutable.

Référence d'usage normal : [OpenOrbis using_library](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/v0.5.4/samples/using_library/README.md).

## 🎮 Procédure future (non exécutable actuellement)
- [ ] Qualifier le mode de liaison, le format du module, les exports et le PKG de test contenant exactement le module et le consommateur.
- [ ] Sur PS4 personnelle, lancer la sonde après coordination. Relever les messages MODULE_PROBE : BEGIN, LOAD, RESOLVE, CALL, UNLOAD, END.
- [ ] Vérifier le retour attendu ; un échec est un résultat, ne jamais contourner le refus. Ne rien conclure sur les modules téléchargés.

⚪ Aucun test réel. Aucun binaire distribué.
