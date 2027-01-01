# 🎮 Compatibilité Mesa statique Orbis

> Version : 1.2 | Dernière mise à jour : 2026-12-31 14:32 (Europe/Paris)

Le klog VLC 01.01 signale l’échec de la requête de mémoire physique, après le démarrage du GPU. Le port Kodi avait établi la stratégie : si sysconf ne fournit pas de pages physiques, utiliser uniquement le budget de mémoire directe mesuré dans l’application et le déclarer comme tel ; aucune valeur arbitraire. L’ICD Vulkan statique n’expose pas de couches externes, leur énumération est vide. Ces deux adaptations sont facultatives, réservées à la pile Mesa statique qualifiée du Kit, pas au runtime commun. Les autres requêtes sont déléguées. Le libc statique du SDK résout le numéro Orbis 47 vers 200809 ; le fournisseur utilise donc getpagesize(), dont le contrat Orbis est 16 Kio, au lieu de confondre une option POSIX avec une taille. Ce cas est reproduit par le test hôte.

Les fonctions sont liées avec les options `--wrap=sysconf` et `--wrap=vk_icdGetInstanceProcAddr`. Le test hôte couvre les erreurs, le budget mesuré et la délégation. Une liaison Orbis ne vaut pas initialisation réelle de l’écran. Aucun changement de privilèges.

## Cache Zink : identité manquante

VLC 01.02 franchit le budget mémoire, puis SIGSEGV à l’adresse 0x4. La symbolication de l’ELF exact (base console 0x400000) identifie build_id_length -> disk_cache_init -> eglInitialize. La note d’identité n’est pas présente dans cet exécutable. Le fournisseur zink-cache-guard recompilant un seul membre de Gallium refuse le cache si la note est absente ou sa longueur invalide, avec diagnostic explicite. Une note valide conserve le cache. Aucun changement de code d’affichage ou des shaders eux-mêmes.

Le même objet Mesa natif est utilisé en Debug et Release ; un seul préfixe actif est conservé. Pour toute nouvelle application GLES/EGL Orbis utilisant la pile Mesa du Kit, consommer les deux fournisseurs et le runtime standard : pkg-config --static --libs ps4-kit-zink-cache-guard egl glesv2 ps4-kit-egl-compat.

La première entrée est l’objet de substitution avant les archives Mesa. Vérifier la carte de lien : le membre zink_screen.c.o de Gallium ne doit pas être extrait. Les entrées Zink, les wrappers et les deux modules du paquet proviennent alors de composants communs du Kit. Aucune copie Gallium supplémentaire.

**CMake (2027-01-01)** : la cible exportée PS4Kit::Graphics inclut automatiquement les deux fournisseurs installés à côté du SDK, avec le mode Debug/Release de l’application et l’objet Zink avant les archives Mesa. Ne pas les ajouter une deuxième fois. PS4_KIT_GRAPHICS_PROVIDERS permet de préciser un autre dossier parent si nécessaire. Pour les programmes sans CMake, le contrat pkg-config explicite ci-dessus reste inchangé pendant la migration. Après la sonde 01.03 (EGL_NOT_INITIALIZED), l’objectif est que la sonde et les futures applications CMake consomment les mêmes correctifs que VLC, sans changer l’initialisation système.
