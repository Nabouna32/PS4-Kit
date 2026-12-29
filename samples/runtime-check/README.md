# Diagnostic du runtime Orbis

Ce programme autonome teste les issues #33 et #24. Utiliser un export PS4 Kit qualifié avec la disposition Orbis de `struct stat`.

```bash
id=$(cat samples/runtime-check/{CMakeLists.txt,main.cpp} "$SDK/sdk-manifest.json" | sha256sum | cut -c1-16)
cmake -G Ninja -S samples/runtime-check -B build/runtime-check \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DBUILD_ID="$id" -DCMAKE_BUILD_TYPE=Release
cmake --build build/runtime-check
```

Le programme écrit dans `/data/ps4-kit/runtime-check.log` et dans le journal système, puis demande la fermeture. Chaque exécution ajoute un bloc. Vérifier le dernier identifiant de build et la présence de la ligne `END`.

| Repère | Contrôle |
|---|---|
| `#33 PASS` | Fichier de 4 096 octets, taille par seek, mode, blocs, dates, cohérence stat/fstat et sentinelles mémoire |
| `#24 BEFORE_THROW` | Début du test de déroulement de pile |
| `#24 PASS caught=24 destroyed=1` | Exception interceptée et destructeur appelé une fois |

Le fichier temporaire est créé en mode exclusif. Si le nom est occupé, le test échoue sans écraser le fichier existant. Chaque ligne `#33` identifie le contrôle effectué, notamment les identifiants de périphérique et d’inode. En cas d’échec, examiner les valeurs brutes et l’horloge de la console. Une fin de rapport absente ne permet pas de conclure à une réussite.
