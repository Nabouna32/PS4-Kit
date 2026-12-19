# Produire un export LLVM 22

[Compiler une application](profil-llvm22.md) · [Préparer Mesa](kodi-mesa-offscreen.md) · [VideoOut](kodi-mesa-native.md)

## Entrées

Le [verrou du runtime](../toolchain/kodi-runtime.lock) identifie les archives LLVM 22.1.2
et OpenOrbis 0.5.4. Utiliser des chemins absolus et des sorties neuves.
Le kit conserve les licences des composants tiers.

```bash
./ps4-kit prepare --llvm-archive "$LLVM" --openorbis-archive "$OPENORBIS" --output "$RUNTIME"
./ps4-kit build-runtime "$RUNTIME"
./ps4-kit inputs --openorbis-archive "$OPENORBIS" --output "$C_INPUTS"
```

## Construire et vérifier

Préparer le dossier de travail Mesa selon les guides ci-dessus. Depuis un dépôt propre,
utiliser les mêmes entrées pour la qualification graphique et l’export.

```bash
args=(--workspace "$WORK" --runtime "$RUNTIME" --c-inputs "$C_INPUTS" --openorbis-archive "$OPENORBIS")
./ps4-kit mesa --native-videoout "${args[@]}" --output "$QUALIFIED"
./ps4-kit export "${args[@]}" --qualified "$QUALIFIED" --output "$SDK"
./ps4-kit verify --output "$SDK"
./ps4-kit check "$SDK"
```

- Pour un sysroot avec `st_size` à l’octet 72 de `struct stat`, ajouter `--mesa-source "$MESA_SOURCE"` aux deux commandes qui utilisent `args`.
- Pour remplacer la sonde EGL intégrée, passer `--probe /chemin/main.c` à `mesa`. La preuve enregistre l’empreinte du fichier.
- Pour reconstruire les objets du runtime séparément, utiliser `./ps4-kit runtime --sdk "$SDK" --output "$OUT"`. Une modification des wrappers exige un nouvel export complet.

## Compatibilité

Le nom de profil `kodi-llvm22-native`, les anciens en-têtes et certains noms de fichiers
restent présents pour les manifestes et preuves existants. Aucune source d’application
n’est requise. Chaque port maintient ses propres scénarios d’intégration.
