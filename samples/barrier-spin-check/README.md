# 🧵 Barrières et verrous tournants POSIX

> Version : 1.0 | Dernière mise à jour : 2027-01-02 16:29 (Europe/Paris)

## 📌 Objectif

Vérifier sur hôte la sémantique POSIX ordinaire, sans modifier le runtime. Les tests utilisent uniquement des objets privés au processus, sans accès aux données utilisateur.

## 🧪 Cas

- Trois participants, deux générations, une seule valeur `PTHREAD_BARRIER_SERIAL_THREAD` par génération et visibilité des écritures après rendez-vous.
- Un verrou tournant privé, `EBUSY` si un autre thread le détient, réacquisition, 2 000 incréments protégés, sentinelles et destruction.
- Codes d'erreur explicites ; aucun accès à la représentation interne des objets.

## 🔧 Exécuter sur hôte

Depuis la racine du dépôt :

```bash
build=$(mktemp -d)
cmake -S samples/barrier-spin-check -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build"
ctest --test-dir "$build" --output-on-failure
```

La CI exécute également ce témoin avec Clang et UBSan, sous une limite de 10 secondes.

## 📊 État

| Vérification | Résultat |
|---|---|
| GCC 15.2, UBSan | 🟢 10/10 |
| Clang 23.1.8 hôte, UBSan | 🟢 10/10 |
| CMake/CTest Release | 🟢 1/1 |
| Liaison Orbis / PS4 | ⚪ Non vérifié |

La réussite hôte ne prouve pas une liaison Orbis ni la sémantique sur PS4. Ces vérifications restent distinctes dans [#1062](https://github.com/Nabouna32/PS4-Kit/issues/1062). Aucun paquet, aucun essai matériel.
