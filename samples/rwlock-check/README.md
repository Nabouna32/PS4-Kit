# 🔄 Sonde des verrous POSIX lecture/écriture

> Version : 1.0 | Dernière mise à jour : 2027-01-02 06:47 (Europe/Paris)

## 📌 Résumé

Les déclarations pthread_rwlock dans pthread.h et les symboles publics
de libkernel.so ne garantissent pas la sémantique du runtime Orbis.
Ce témoin ne touche qu'à deux verrous privés du processus et à un
troisième verrou libre ; pas de modification de l'environnement.

## 🧪 Contrat du témoin

- Lecteur principal : le second lecteur réussit, le second écrivain
  non bloquant retourne EBUSY, puis son attente absolue retourne ETIMEDOUT.
- Écrivain principal : les deux trylock retournent EBUSY, puis
  l'attente de lecture absolue retourne ETIMEDOUT.
- Échéance CLOCK_REALTIME de 60 ms ; temps monotone mesuré et
  garde de libération principale après 350 ms. Le résultat est refusé
  si le thread acquiert le verrou au lieu d'expirer. La garde ne
  garantit pas de récupérer une primitive bloquée.
- Verrou libre : les deux variantes timed réussissent même avec une
  échéance passée ; chaque succès est suivi d'un unlock, puis destroy.
- Les codes natifs, échéances et anomalies sont journalisés sans
  inventer de résultat ; aucun test de priorité ou d'équité entre threads.

Références : [POSIX pthread_rwlock_timedrdlock](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_rwlock_timedrdlock.html),
[pthread_rwlock_timedwrlock](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_rwlock_timedwrlock.html)
et [pthread_rwlock_trywrlock](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_rwlock_trywrlock.html).
Contrats de référence, non preuve Orbis.

## 📊 Vérifications locales

SDK actif bec324f76ea19bf33f5b1d534a54bb52ff73a12f,
manifeste fa45d693b49f78b6684fa5b447e91216b80c35125520f23088d2f122339a93b1,
LLVM 23.1.8, BUILD_ID e431c1849ed3385d.

| Contrôle | Résultat |
|---|---|
| GCC 15.2 et Clang 23.1.8 hôte + UBSan | 🟢 EBUSY, ETIMEDOUT et 60 ms dans les deux cas, verrou libre OK |
| CMake/CTest hôte Release | 🟢 1/1, 0,71 s |
| ELF Orbis Debug | 🟢 94269a21eb1cf85f8a2907fd7e077b408ed84ce6da71467f8cbc6ece91158a03 |
| ELF Orbis Release | 🟢 caa44413a8b23e8be77699b61e7cfb38ec77bec6ef4280bc357d410762f4eb68 |
| Sémantique sur PS4 | ⚪ À tester |

Les liaisons D/R référencent les neuf fonctions pthread_rwlock init,
destroy, rdlock, wrlock, unlock, tryrdlock, trywrlock, timedrdlock et
timedwrlock, et importent libkernel.so. Aucune exécution PS4 ni PKG.

## 🎮 Procédure future sur demande

1. Compiler Debug avec le SDK actif et BUILD_ID du source.
2. Sur demande de Benjamin uniquement, lancer le témoin journalisé ;
   relever RWLOCK BEGIN, les trois cas, les durées, tous codes et RWLOCK END.
3. En cas de retour inattendu ou absence de fin, ne pas relancer en
   boucle ; revenir au menu si nécessaire et conserver les résultats.
4. Mettre à jour [#1048](https://github.com/Nabouna32/PS4-Kit/issues/1048)
   et la [grille permanente](../../docs/a-tester.md) avec le candidat
   et le journal réels.
