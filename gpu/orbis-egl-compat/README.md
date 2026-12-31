# 🎮 Compatibilité Mesa statique Orbis

> Version : 1.0 | Dernière mise à jour : 2026-12-31 14:15 (Europe/Paris)

Le klog VLC 01.01 signale l’échec de la requête de mémoire physique, après le démarrage du GPU. Le port Kodi avait établi la stratégie : si sysconf ne fournit pas de pages physiques, utiliser uniquement le budget de mémoire directe mesuré dans l’application et le déclarer comme tel ; aucune valeur arbitraire. L’ICD Vulkan statique n’expose pas de couches externes, leur énumération est vide. Ces deux adaptations sont facultatives, réservées à la pile Mesa statique qualifiée du Kit, pas au runtime commun. Les autres requêtes sont déléguées.

Les fonctions sont liées avec les options `--wrap=sysconf` et `--wrap=vk_icdGetInstanceProcAddr`. Le test hôte couvre les erreurs, le budget mesuré et la délégation. Une liaison Orbis ne vaut pas initialisation réelle de l’écran. Aucun changement de privilèges.
