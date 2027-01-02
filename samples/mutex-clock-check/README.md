# 🔒 Sonde des mutex POSIX temporisés

> Version : 1.0 | Dernière mise à jour : 2027-01-02 08:21 (Europe/Paris)

## 📌 Résumé

Les déclarations pthread_mutex de pthread.h et les symboles publics de
libkernel.so sont présents. Le témoin vérifie les mutex privés du
processus, sans modifier l'environnement ni les privilèges. Il ne
répète pas les conditions #1046 ou les verrous lecture/écriture #1048.

## 🧪 Contrat du témoin

- Mutex NORMAL, propriétaire principal : trylock d'un second thread
  attendu EBUSY. Échéance absolue CLOCK_REALTIME de 60 ms attendue
  ETIMEDOUT ; mesure CLOCK_MONOTONIC, libération de garde après 350 ms.
- Deuxième mutex NORMAL : même conflit initial, échéance 1000 ms,
  acquisition attendue lorsque le propriétaire libère après 60 ms.
- Verrou libre NORMAL : timedlock réussi malgré une échéance passée.
- Types RECURSIVE et ERRORCHECK explicitement choisis : première
  acquisition libre malgré échéance passée, récursion autorisée ou
  auto-acquisition refusée par EDEADLK. Aucun comportement du type
  DEFAULT supposé ; aucune lecture des structures opaques.
- Chaque succès est associé à un unlock par son propriétaire.
  Les résultats attendus et codes sont enregistrés ; la garde
  ne garantit pas de récupérer une primitive bloquée.

## 📊 Vérifications locales

SDK actif 8188adac1668513a0548a363e5e993ba98ff2fa3,
manifeste 3e38832c6f46908438412749bd1aad53080837dec24fce79ff6c0d61b2180488,
LLVM 23.1.8, BUILD_ID 85f691e75c0c3156.

| Contrôle | Résultat |
|---|---|
| GCC 15.2 et Clang 23.1.8 hôte + UBSan | 🟢 EBUSY, ETIMEDOUT (60 ms), acquisition après libération (65 ms), trois types corrects |
| CMake/CTest hôte Release | 🟢 1/1, 0,42 s |
| ELF Orbis Debug | 🟢 f0d8b69187a99ccc6454c2e93ac3eb588d366eb4bd1a7bc7ef1461bc4d30ecc0 |
| ELF Orbis Release | 🟢 08f5d471a9a1b50d3c6ffd3b3d064e4ec0aea18f20256e7a2f691f0f0fbf6b9d |
| Sémantique sur PS4 | ⚪ À tester |

Les liaisons D/R référencent pthread_mutex init, destroy, lock, unlock,
trylock, timedlock, pthread_mutexattr init, settype, destroy, ainsi que
pthread_create et pthread_join, et importent libkernel.so. Aucune
exécution PS4 ni PKG.

## 🎮 Procédure future sur demande

1. Compiler Debug avec le SDK actif et BUILD_ID du source.
2. Sur demande de Benjamin uniquement, exécuter le témoin journalisé ;
   relever MUTEX BEGIN, les cinq cas, les durées, codes et MUTEX END.
3. En cas d'absence de fin, ne pas relancer en boucle ; conserver le
   résultat et revenir au menu si nécessaire.
4. Mettre à jour [#1050](https://github.com/Nabouna32/PS4-Kit/issues/1050)
   et la [grille permanente](../../docs/a-tester.md) avec le candidat
   et le journal réels.
