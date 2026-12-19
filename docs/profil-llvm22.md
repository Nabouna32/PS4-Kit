# Profil LLVM 22 — intégration de référence

> Version : 1.0 | Dernière mise à jour : 2026-12-19 19:22 (Europe/Paris)

[Kit commun](integration.md) · [Contrat de l’export](kodi-sdk.md)

Le profil candidat Kodi utilise LLVM 22.1.2, libc++/libc++abi/libunwind 22.1.2, les en-têtes OpenOrbis 0.5.4 et des caractères larges de 16 bits. Il est séparé du profil historique LLVM 21. Versions, URL de référence et empreintes des archives : `toolchain/kodi-runtime.lock`. LLVM conserve Apache-2.0 WITH LLVM-exception ; les en-têtes OpenOrbis conservent leurs notices. Ce diagnostic ne redistribue aucune bibliothèque tierce.

Depuis la racine du kit, avec les archives identifiées par le verrou et un répertoire de sortie inexistant :

```bash
python3 -B toolchain/test-kodi-runtime.py
python3 -B toolchain/prepare-kodi-runtime.py prepare \
  --llvm-archive /chemin/llvm-project-22.1.2.src.tar.xz \
  --openorbis-archive /chemin/openorbis-0.5.4.tar.gz \
  --output /chemin/kit-kodi-runtime
bash toolchain/build-kodi-runtime.sh /chemin/kit-kodi-runtime
python3 -B toolchain/qualify-kodi-runtime.py \
  --workspace /chemin/kit-kodi-runtime \
  --kodi /chemin/Kodi-PS4 \
  --output /chemin/kit-kodi-runtime/qualification
```

La préparation vérifie les empreintes, extrait les sources nécessaires et uniquement les en-têtes OpenOrbis, applique les adaptations de plateforme et enregistre l'identité des arbres. Le build vérifie cette identité, reconstruit les trois bibliothèques et les installe dans son sysroot isolé.
## Reconstruire le runtime local

Pour une application utilisant déjà un export LLVM 22 vérifié

```bash
python3 -B toolchain/export-kodi-sdk.py runtime --sdk "$SDK" --output "$OUT"
```

Choisir un nouveau répertoire extérieur au SDK. Les cinq objets et le
fichier des wrappers deviennent disponibles ensemble. Une erreur de
compilation laisse le chemin libre pour relancer la même commande.
Si les wrappers changent, régénérer l’export avant de relier l’application.
