# 🔄 Cycle de vie des ressources

> Version : 1.1 | Dernière mise à jour : 2026-12-30 05:41 (Europe/Paris)

## 📌 Résumé

`<ps4-kit/lifecycle.h>` orchestre les ressources déclarées par une application. Celle-ci transmet les transitions sur un seul fil et conserve le contrôle des opérations natives. Le kit ne stocke aucune identité.

## 🔌 Sources et propriété

OpenOrbis 0.5.4 déclare `sceUserServiceGetEvent` pour login/logout, `sceUserServiceGetForegroundUser` pour l’utilisateur au premier plan et `sceSysmoduleIsLoaded` pour les modules. Le [témoin](../toolchain/test-lifecycle.c) vérifie leur liaison. L’événement de connexion seul ne prouve aucun changement de premier plan. Comparer localement le contexte actif avant de signaler un changement. Les prototypes de SystemService pour suspension et réception sont incomplets. Fournir ces événements depuis un mécanisme déjà validé par le consommateur.

Créer une pile par session. Inscrire les dépendances avant les ressources qui les utilisent. Conserver les modules partagés au niveau du processus. Un module préchargé est emprunté et ne doit pas être déchargé par la session. Le contexte de chaque opération garde son propre handle et sa propriété jusqu’à libération. Ne pas remplacer un handle par celui du nouvel utilisateur avant fermeture.

## 🧩 Utilisation

Initialiser `Ps4KitSession s = {resources, count, 0, PS4_KIT_IDLE, 0, 0};`. Garder le tableau et les contextes valides et stables. Sérialiser les appels sans réentrance. Les callbacks retournent zéro sur succès et leur code natif sinon. Un échec d’acquisition doit laisser la ressource non détenue. Chaque callback nettoie ses acquisitions partielles.

| Événement transmis à ps4_kit_transition | Résultat |
|---|---|
| PS4_KIT_STARTED | Ouvrir dans l’ordre, annuler les acquisitions réussies si une suivante échoue |
| PS4_KIT_INTERRUPTED | Après arrêt des travailleurs et restitution des images, libérer en ordre inverse |
| PS4_KIT_RESUMED | Rouvrir à partir du contexte courant |
| PS4_KIT_USER_CHANGED | Fermer puis rouvrir si actif, attendre la reprise si suspendu |
| PS4_KIT_STOPPED | Fermeture définitive, répétition sans effet |

La transition renvoie 1 sur succès et 0 sur refus ou erreur. Inspecter phase, acquire_error et release_error. Une libération incertaine bloque les dépendances restantes et toute nouvelle transition. Conserver les contextes concernés et diagnostiquer le code natif. Aucun second essai automatique.

## 🛑 Fermeture d'une application · #621

Le runtime applicatif conserve le contrat historique de sortie : demander au shell la fermeture avec son API applicative existante, attendre la fin du processus, puis terminer sans teardown CRT si le shell ne le fait pas. Un processus local explicitement configuré ne ferme pas l'application entière.

En Debug seulement, deux diagnostics bornés distinguent le retour de l'appel au shell (`exit: shell returned rc=…`) du repli après expiration (`exit: shell timeout; ending process with _exit(…)`). Si le processus est terminé pendant l'appel, l'absence du premier marqueur est possible. Aucun retour synchrone ne démontre à lui seul un arrêt normal ou un crash.

- [x] Compilation ciblée Debug/Release de `43a41bb0` avec LLVM 23.1.8 et SDK actif ; symboles `ps4_kit_exit` et `__wrap_exit` présents dans les deux objets ; marqueurs présents en Debug uniquement.
- [ ] Essai réel coordonné avec [Kodi #924](https://github.com/Nabouna32/Kodi-PS4/issues/924) : quitter le candidat, corréler les marqueurs au retour menu et à la fin du processus ; rechercher une erreur fatale éventuelle. Le code Syscore 0x80aa001a n'est pas encore interprété.

Aucune modification de la séquence de terminaison, du délai ni des droits. Le SDK actif reste inchangé à ce stade.

## 🧪 Essai PS4 différé · #211

- [ ] Après accord, démarrer une lecture autorisée avec audio, vidéo et réseau. Relever uniquement compteurs, phases et codes.
- [ ] Interrompre puis reprendre trois fois. Vérifier horloges recalées, absence de surface encore détenue, réseau rétabli ou erreur explicite.
- [ ] Si disponible, changer d’utilisateur local. Vérifier extinction des anciennes ressources puis fermeture unique, y compris si la session est suspendue. Ne consigner aucun identifiant.
