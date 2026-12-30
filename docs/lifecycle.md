# 🔄 Cycle de vie des ressources

> Version : 1.3 | Dernière mise à jour : 2026-12-30 09:03 (Europe/Paris)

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

La transition renvoie 1 sur succès et 0 sur refus ou erreur. Inspecter phase, acquire_error et release_error. Une libération incertaine bloque les dépendances restantes et toute nouvelle transition. Conserver les contextes concernés et diagnostiquer le code natif. Aucun second essai automatique. Le contrat #655 refuse toute phase incohérente avec le décompte de ressources (RUNNING exige la totalité ; IDLE, SUSPENDED et CLOSED aucune) ainsi qu'une fonction de fermeture absente pour une ressource détenue, avant mutation ou appel. Une fermeture devenue impossible pendant une transition reste incertaine ; le tableau des callbacks doit rester stable comme avant. Tests #655 : faux succès et déréférencement nul reproduits séparément sur l'ancien en-tête (assertion et ASan), cinq phases incohérentes et deux refus de fermeture sans effet, parcours normal et UNCERTAIN conservés. ASan/UBSan C/C++ verts ; liaisons Orbis ciblées avec en-tête candidat et SDK 1813019/LLVM 23.1.8 : Debug C/C++ 793 760/794 248 octets, Release 763 496/763 640. Aucun export actif ni essai matériel.

## 🛑 Fermeture d'une application · #621

Le runtime applicatif conserve le contrat historique de sortie : demander au shell la fermeture avec son API applicative existante, attendre la fin du processus, puis terminer sans teardown CRT si le shell ne le fait pas. Un processus local explicitement configuré ne ferme pas l'application entière.

En Debug seulement, deux diagnostics bornés distinguent le retour de l'appel au shell (`exit: shell returned rc=…`) du repli après expiration (`exit: shell timeout; ending process with _exit(…)`). Si le processus est terminé pendant l'appel, l'absence du premier marqueur est possible. Aucun retour synchrone ne démontre à lui seul un arrêt normal ou un crash.

- [x] Compilation ciblée Debug/Release de `43a41bb0` avec LLVM 23.1.8 et SDK actif ; symboles `ps4_kit_exit` et `__wrap_exit` présents dans les deux objets ; marqueurs présents en Debug uniquement.
- [ ] Essai réel coordonné avec [Kodi #924](https://github.com/Nabouna32/Kodi-PS4/issues/924) : quitter le candidat, corréler les marqueurs au retour menu et à la fin du processus ; rechercher une erreur fatale éventuelle. Le code Syscore 0x80aa001a n'est pas encore interprété.

Aucune modification de la séquence de terminaison, du délai ni des droits. Le SDK actif reste inchangé à ce stade.

## 🧵 Verrou partagé stdio · #647

Le runtime conserve son verrou récursif unique autour de la sortie stdio partagée ; la voie historique de formatage privée sur pile (`vfprintf` interne) reste sans ce verrou. Une initialisation ou qualification du mutex échouée, ou une acquisition refusée, n’autorise plus un appel libc non protégé. `printf`/`fprintf`/fonctions `put*` et `fflush` retournent EOF, `fwrite` retourne zéro ; `perror` (retour `void`) ne lance pas un autre journal. L’erreur positive de pthread devient `errno` (EIO pour un code non POSIX) et indique explicitement pourquoi la sortie n’a pas pu être réalisée. À chaque acquisition réelle, le résultat de libc conserve son errno si la libération est réussie ; un échec de libération est signalé, le verrou devient indisponible pour les appels suivants, aucune libération fictive. L’écriture déjà effectuée ne peut pas être annulée. La profondeur TLS diagnostique est équilibrée.

🟢 [Témoin hôte](../toolchain/test-stdio-lock.cpp) ASan/UBSan : 11 scénarios, dont deux threads (200 appels partagés), récursion, FILE privé, échecs de once/attribut/type/init/destruction/acquisition/libération. Le cas d'acquisition refusée échoue avec l’ancien runtime mais passe avec le nouveau ; errno préservé sur une sortie réussie. Objets Orbis avec LLVM 23.1.8 et SDK 1813019 : Debug 35 896 octets, Release 11 944 ; les 15 symboles publics restent identiques, seule nouvelle référence `__errno_location`. Aucun SDK actif modifié, aucun test matériel ni nouvelle prétention de sécurité en contexte de signal. Le verrou récursif n'établit pas à lui seul la sûreté async-signal des fonctions stdio.

## 🧪 Essai PS4 différé · #211

- [ ] Après accord, démarrer une lecture autorisée avec audio, vidéo et réseau. Relever uniquement compteurs, phases et codes.
- [ ] Interrompre puis reprendre trois fois. Vérifier horloges recalées, absence de surface encore détenue, réseau rétabli ou erreur explicite.
- [ ] Si disponible, changer d’utilisateur local. Vérifier extinction des anciennes ressources puis fermeture unique, y compris si la session est suspendue. Ne consigner aucun identifiant.
