# GoldHEN au démarrage

Le runtime PS4 Kit peut demander à GoldHEN d'appliquer la commande SDK 2 au processus au démarrage, avant `main()`. Le runtime conserve la structure de sauvegarde pendant toute la durée de vie du processus.

## Comportement

- Par défaut, l'intégration est activée dans les builds du runtime.
- Elle suppose que GoldHEN est déjà chargé et que l'interface syscall 500 est disponible.
- L'appel ne remplace pas les contrôles d'accès propres aux fichiers et ressources.
- Ce réglage ne restaure pas automatiquement les identifiants précédents à la fermeture : la commande SDK 3 nécessite la structure de sauvegarde et une décision explicite de l'application.

## Désactivation

L'option est intégrée à la compilation du runtime lors de l'export SDK ou de sa reconstruction locale :

```sh
./ps4-kit export --workspace ... --runtime ... --c-inputs ... \
  --openorbis-archive ... --qualified ... --output ... --goldhen-startup off
```

Le choix est explicite et vaut `on` par défaut. Pour reconstruire le runtime local d'un SDK déjà installé, utiliser `./ps4-kit runtime --sdk ... --output ... --goldhen-startup off`.

L'option agit sur les objets du runtime produits pendant cette opération ; elle n'est pas rétroactive sur un SDK déjà exporté et ne peut pas être activée/désactivée en passant simplement une macro à l'application qui se lie à un runtime précompilé. La macro interne `-DPS4_KIT_DISABLE_GOLDHEN_STARTUP=1` est ajoutée automatiquement lorsque l'option vaut `off`.

## Vérification

Les contrôles hôte ne peuvent pas valider l'effet de syscall 500 sur une console. Tester sur une PS4 de développement avec GoldHEN chargé et vérifier les accès nécessaires à l'application. Sans GoldHEN, l'appel peut être indisponible : le runtime ignore temporairement `SIGSYS` pendant l'appel, puis restaure le gestionnaire précédent. Le succès de la commande n'est pas garanti et doit être vérifié sur console.

Référence d'interface : [GoldHEN Plugins SDK — System Call Interface](https://deepwiki.com/GoldHEN/GoldHEN_Plugins_SDK/3.3-system-call-interface).
