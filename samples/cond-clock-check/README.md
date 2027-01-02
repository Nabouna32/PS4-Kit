# ⏱️ Sonde des conditions POSIX et de leurs horloges

> Version : 1.0 | Dernière mise à jour : 2027-01-02 05:42 (Europe/Paris)

## 📌 Résumé

Les en-têtes pthread.h du Kit déclarent les conditions et le choix de
leur horloge. Les symboles sont présents dans libkernel.so ; aucune
preuve d'exécution cible ne découle de leur présence. Cette sonde
complète les tests d'attente absolue de clock_nanosleep et de sémaphores.

## 🧪 Contrat du témoin

- Relire l'horloge par défaut (CLOCK_REALTIME), puis chercher explicitement
  CLOCK_MONOTONIC avec setclock et getclock ; noter un refus au lieu de
  faire passer l'horloge par défaut pour le résultat monotone.
- Pour chaque horloge, établir une échéance absolue de 60 ms sans
  prédicat vrai ; attendre ETIMEDOUT et contrôler le temps monotone
  écoulé. Un thread signale une garde après 400 ms pour ne pas dépendre
  uniquement de l'interprétation de l'échéance.
- Établir une seconde échéance de 1 s quand le thread signale après
  40 ms ; attendre retour zéro et prédicat vrai.
- Vérifier le retour du mutex ERRORCHECK, les codes des deux threads,
  join, destruction du mutex, de la condition et des attributs.
- Les réveils spontanés sont tolérés sans prédicat vrai, au plus seize
  appels ; chaque anomalie est visible. Le signaleur est une garde
  applicative, pas une garantie contre une primitive native complètement
  bloquée.

Références : [pthread_cond_timedwait (FreeBSD)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+9.3-RELEASE&query=pthread_cond_timedwait&sektion=3)
et [attributs des conditions](https://man.freebsd.org/cgi/man.cgi?apropos=0&manpath=FreeBSD+10.0-RELEASE+and+Ports&query=pthread_condattr_setclock&sektion=3).
Ce sont les contrats POSIX/FreeBSD de référence, non une attestation
du runtime Orbis. Aucune modification du SDK runtime, du démarrage, des
privilèges, de l'horloge système, du réseau ou des données.

## 📊 Vérifications locales

SDK actif 301b74edced750e05451bcf380775a602ac2c44a,
manifeste 9bcc83b230c1a5dd70cc3d0c9df04004fb0361d4a02561f08a3cf3a433a91e1f,
LLVM 23.1.8, BUILD_ID 5283ce0a94e36ff4.

| Contrôle | Résultat |
|---|---|
| GCC 15.2 et Clang 23.1.8 hôte + UBSan | 🟢 Deux échéances 60 ms, deux signaux 40 ms, tous retours attendus |
| CMake/CTest hôte Release | 🟢 1/1, 0,88 s |
| ELF Orbis Debug | 🟢 3b0db8318756566d5ab833eef15a32506612bfee35d57202246c3af10ea0989e |
| ELF Orbis Release | 🟢 27ffe7ec90039f08887689763e45237fbddb1e9b289a0f01c61d775b41aa5b7d |
| Horloges, délais et mutex sur PS4 | ⚪ À tester |

Les liaisons D/R référencent les cinq fonctions pthread_condattr_getclock,
pthread_condattr_setclock, pthread_cond_timedwait, pthread_cond_signal,
pthread_cond_broadcast, avec libkernel.so parmi les imports.
Aucun test matériel ni PKG.

## 🎮 Procédure future sur demande

1. Compiler Debug avec le SDK actif et BUILD_ID du source.
2. Sur demande de Benjamin uniquement, armer le journal puis lancer
   la sonde, noter COND BEGIN, les quatre cas, les durées, tous codes
   d'erreur et COND END.
3. En cas de retour inattendu ou absence de fin, ne pas relancer en
   boucle ; revenir au menu si nécessaire et conserver les résultats.
4. Mettre à jour [#1046](https://github.com/Nabouna32/PS4-Kit/issues/1046)
   et la [grille permanente](../../docs/a-tester.md) avec le candidat
   et le journal réels.
