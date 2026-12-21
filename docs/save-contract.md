# 🔬 Simuler les transactions de sauvegarde par utilisateur (#219)

> Version : 1.0 | Dernière mise à jour : 2026-12-21 19:21 (Europe/Paris)

## 📌 Résumé
Une valeur par utilisateur en mémoire. La préparation conserve la dernière version validée. Vérifier le propriétaire à chaque étape. Un changement de compte, une interruption avant validation ou un dépassement de quota invalide la transaction. La fermeture est répétable.

## 🧪 Vérification
Lancer `python3 -B toolchain/test-save-contract.py`. Scénario synthétique sur hôte, sans console ni compte.

## 🧭 Limites du SDK
Pour les fichiers privés, l’application gère la séparation par utilisateur, la place temporaire et la reprise après interruption dans un répertoire autorisé. SaveData et SaveDataDialog figurent dans les sources Orbis disponibles. Leurs droits, le montage et les quotas système restent inconnus pour une application indépendante. Aucun service exporté ici. Les quatre octets simulés concernent la valeur finale et ne mesurent ni espace disque ni durabilité. Après accord, utiliser uniquement un emplacement jetable neuf, vérifier la restitution et ne jamais ouvrir une sauvegarde existante.
