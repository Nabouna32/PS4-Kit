# 🔄 Cycle de vie des ressources

> Version : 1.0 | Dernière mise à jour : 2026-12-21 09:57 (Europe/Paris)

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

## 🧪 Essai PS4 différé · #211

- [ ] Après accord, démarrer une lecture autorisée avec audio, vidéo et réseau. Relever uniquement compteurs, phases et codes.
- [ ] Interrompre puis reprendre trois fois. Vérifier horloges recalées, absence de surface encore détenue, réseau rétabli ou erreur explicite.
- [ ] Si disponible, changer d’utilisateur local. Vérifier extinction des anciennes ressources puis fermeture unique, y compris si la session est suspendue. Ne consigner aucun identifiant.
