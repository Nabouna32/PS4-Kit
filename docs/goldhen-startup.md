# GoldHEN au démarrage

Le runtime PS4 Kit peut demander à GoldHEN d'appliquer la commande SDK 2 au processus au démarrage, avant `main()`. Le runtime conserve la structure de sauvegarde pendant toute la durée de vie du processus.

## Comportement

- Par défaut, l'intégration est activée dans les builds du runtime.
- Elle suppose que GoldHEN est déjà chargé et que l'interface syscall 500 est disponible.
- L'appel ne remplace pas les contrôles d'accès propres aux fichiers et ressources.
- Ce réglage ne restaure pas automatiquement les identifiants précédents à la fermeture : la commande SDK 3 nécessite la structure de sauvegarde et une décision explicite de l'application.

## Désactivation

Pour compiler le runtime sans l'appel au démarrage, définir :

```sh
-DPS4_KIT_DISABLE_GOLDHEN_STARTUP=1
```

Cette macro doit être présente lors de la compilation de `runtime/ps4_runtime.cpp` (elle n'est pas rétroactive si l'on ne fait que recompiler le code de l'application contre un runtime déjà construit).

## Vérification

Les contrôles hôte ne peuvent pas valider l'effet de syscall 500 sur une console. Tester sur une PS4 de développement avec GoldHEN chargé et vérifier les accès nécessaires à l'application. Sans GoldHEN, l'appel peut être indisponible : le runtime ignore temporairement `SIGSYS` pendant l'appel, puis restaure le gestionnaire précédent. Le succès de la commande n'est pas garanti et doit être vérifié sur console.

Référence d'interface : [GoldHEN Plugins SDK — System Call Interface](https://deepwiki.com/GoldHEN/GoldHEN_Plugins_SDK/3.3-system-call-interface).
