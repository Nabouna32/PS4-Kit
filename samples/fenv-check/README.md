# 🧮 Sonde d'environnement flottant C

> Version : 1.0 | Dernière mise à jour : 2027-01-02 02:17 (Europe/Paris)

## 📌 Résumé

Les symboles fenv et nearbyint sont disponibles dans la libc du Kit,
mais leur présence ne démontre ni les quatre arrondis réels ni
l'isolation de l'état flottant entre threads. Ce témoin indépendant
utilise uniquement les fonctions standard C/POSIX déjà déclarées.
Aucune modification de démarrage, de droits, de fichiers, du réseau,
d'affinité ou de priorité ; aucune exception explicitement déclenchée.

## 🧪 Contrat du témoin

- Sauvegarder l'environnement du thread principal, appeler feholdexcept,
  vérifier le mode et les résultats de nearbyint sur les deux nombres
  exacts ±1,5 pour les quatre modes. Le compilateur respecte les arrondis
  et l'appel dynamique interdit le repli en constante.
- Vérifier l'absence de FE_INEXACT après nearbyint.
- Créer un seul thread POSIX, vérifier l'héritage du mode descendant,
  le changement dans ce thread vers le mode montant, le résultat et la
  restauration de son état. Après join, le mode du thread principal
  doit rester descendant.
- Restaurer le contexte principal dans tous les cas où sa sauvegarde
  avait réussi. Le résultat doit restituer son mode et ses drapeaux.
  Un échec est visible et la sonde retourne 1.

Références : contrat C/POSIX [fenv.h](https://pubs.opengroup.org/onlinepubs/9799919799/basedefs/fenv.h.html),
[nearbyint](https://pubs.opengroup.org/onlinepubs/9799919799/functions/nearbyint.html)
et [pthread_create](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_create.html)
(héritage de l'environnement flottant). La sonde ne revendique pas
la conformité de toutes les opérations mathématiques ni la sûreté de
l'ensemble de la libc.

## 📊 Vérifications locales

SDK actif b607bc96d97b6a127fc73c6fbc54edcd27fe30d8,
manifeste 33105f42403a7db770c1eab2c36faa573ed7f3b87f02bed64516bfb77a61b595,
LLVM 23.1.8, BUILD_ID ff865aabc844bba0.

| Contrôle | Résultat |
|---|---|
| GCC 15.2 et Clang 23.1.8 hôte + UBSan | 🟢 4 modes, thread et restauration |
| CMake/CTest hôte Release | 🟢 |
| ELF Orbis Debug | 🟢 167cb90bcbe9e4a40ddb66fcdd5f45920165edb0e7c338d239f428abfd2e178b |
| ELF Orbis Release | 🟢 c84b0f13a1fd6c8019f61038c523b06c58789c5a9efb4ece0a2501eaf8391ba2 |
| PS4 réelle | ⚪ À tester |

Les ELF D/R définissent localement nearbyint et les opérations fenv ;
pthread_create et pthread_join correspondent aux imports libkernel
déjà présents. Cette liaison n'est pas une preuve d'exécution cible.

## 🎮 Procédure future sur demande

1. Compiler le témoin Debug avec le SDK actif et BUILD_ID du source,
   en conservant l'ELF exact. Aucun PKG n'est généré automatiquement.
2. Préparer la session console seulement avec l'accord de Benjamin,
   armer klog avant lancement. Attendre FENV BEGIN puis les quatre
   lignes mode avec valid=1, la ligne thread avec valid=1, restore=0
   avec mode_equal=1, flags_equal=1 puis FENV END valid=1.
3. Relever les erreurs distinctes, sans relancer en boucle si un
   résultat échoue. Aucun test de privilèges, de matériel protégé,
   de données personnelles ni de comparaison sandbox.
4. Mettre à jour la [grille permanente](../../docs/a-tester.md) et
   [#1042](https://github.com/Nabouna32/PS4-Kit/issues/1042) avec la
   révision et les observations réelles ; conserver les cases non
   testées telles quelles.
