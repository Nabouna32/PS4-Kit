# 🧰 PS4 Kit

> Version : 1.21 | Dernière mise à jour : 2027-01-02 12:45 (Europe/Paris)

SDK communautaire pour développer des applications C et C++ sur PlayStation 4 avec [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain).

> [!NOTE]
> **Préversion en sources.** Retrouvez les [versions publiées](https://github.com/Nabouna32/PS4-Kit/releases) et les [changements en préparation](CHANGELOG.md). Le dépôt ne fournit pas de SDK binaire prêt à installer.

**[📊 État actuel du Kit : socle, bibliothèques et limites](docs/README.md)** · [🎮 Suivre les essais PS4 et leurs résultats](docs/a-tester.md)

Le Kit comprend un export de base reproductible et des fournisseurs facultatifs construits séparément. La documentation distingue ce qui est livré dans le sysroot de ce qui doit être construit ou matérialisé par un consommateur.

## 🧪 Premier contrôle sur PC

Sous Linux ou WSL2, installe Python 3, Clang et Clang++ 23 (version du verrou SDK). Placer les outils LLVM verrouillés dans le `PATH` (voir [installation LLVM](docs/sdk-llvm22.md#-llvm-2318-qualifié-et-consommé)). Aucun SDK Orbis ni aucune console ne sont nécessaires pour ce premier contrôle. À la racine du dépôt :

```bash
./ps4-kit check
```

La commande vérifie la fin de vie des objets de thread et les informations d’espace disque. Elle se termine avec le code 0 en cas de succès.

L’aide des deux modes est accessible avec `./ps4-kit check --help`.

Avec un export PS4 Kit qualifié déjà préparé :

```bash
./ps4-kit check /chemin/vers/export
```

Le premier test utilise les compilateurs de l’hôte ; `HOST_CC` et
`HOST_CXX` les sélectionnent sans changer la cible Orbis. Le second
contrôle aussi la compilation et le lien d’un consommateur de l’export.
**Aucun de ces contrôles ne lance une application sur PS4.**

## 🎛️ Modes de compilation

Un seul export PS4 Kit et une ABI commune pour toutes les applications. Recompiler le projet dans un dossier neuf par mode. Garder le même choix pour chaque compilation C/C++ et la liaison.

| Mode | Usage | Effet |
|---|---|---|
| `debug` | Développement | Symboles applicatifs, traces et mesures disponibles |
| `release` | Utilisateur | Optimisation, suppression des traces du kit, du profilage du tas et des chronométrages de présentation |

Avec les pilotes exportés, définir `PS4_KIT_MODE=debug` ou `release` (compatibilité sans sélection explicite, Debug). Avec CMake mono-configuration, utiliser Debug ou Release. RelWithDebInfo et MinSizeRel sélectionnent la politique Release. Une contradiction ou un changement de mode dans le cache est refusé.

```bash
./ps4-kit build release -- "$SDK/bin/ps4-kit-cc" main.c -o app.elf
cmake -S . -B build-debug -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
```

Dans le code, utiliser `PS4_KIT_TRACE("message")` et `PS4_KIT_DEBUG_ONLY(mesurer())` de `<ps4-kit/diagnostics.h>`. Les pilotes incluent cet en-tête et définissent un seul symbole, `PS4_KIT_DEBUG` ou `PS4_KIT_RELEASE`. En Release, les arguments disparaissent aussi. Conserver les erreurs, délais, libérations et actions fonctionnelles en dehors de ces macros. La sortie noyau directe renvoie `-ENOTSUP`. Les fichiers, printf, traces tierces et bibliothèques précompilées gardent leurs propres politiques. La garde de liaison couvre les objets produits avec ces nouveaux pilotes. Les anciens objets doivent être reconstruits.

**Qualification** ajoute à Debug la vérification des pixels dans la [sonde Videodec2](samples/videodec2-check/README.md). Les commandes `./ps4-kit build debug`, `./ps4-kit build release` et `./ps4-kit build qualification` sans commande externe produisent cette sonde dans un dossier neuf. Seuls Debug et Release acceptent `-- commande`.

## 🧭 Compiler avec PS4 Kit

Pour décoder de la vidéo AVC, voir [Videodec2 et la copie NV12](docs/videodec2.md).

Le SDK utilise LLVM 23.1.8 et un export standard réutilisable. Pour connaître son état local, utilisez `./ps4-kit info`. Pour l’actualiser à la demande, suivez le [guide de synchronisation](docs/sdk-llvm22.md#-synchroniser-lexport-standard). Choisissez ensuite les fonctions graphiques nécessaires.

[Premier exécutable](docs/profil-llvm22.md) · [Produire un SDK et migrer](docs/sdk-llvm22.md) · [Intégrer un port](docs/integration.md)

```mermaid
flowchart TD
    A["Application C ou C++"] --> B["Runtime Orbis"]
    A --> C{"Rendu graphique ?"}
    C -->|Non| D["Runtime seul"]
    C -->|Hors écran| E["Mesa et EGL"]
    C -->|Fenêtre native| F["Mesa et EGL avec VideoOut"]
```

Le contrat de fichiers du runtime reste indépendant du rendu. Le [guide technique](docs/README.md) détaille les exports et les options graphiques.

## 📜 Origine et licences

[Licence MIT du Kit](LICENSE) · [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)

Ce fork poursuit le travail de [iHaiDeeZ/ps4-kit](https://github.com/iHaiDeeZ/ps4-kit).
Les composants tiers gardent leurs propres licences et notices.
Les [sources de provenance et crédits des portages](https://github.com/Nabouna32/PS4-Kit/tree/45fd6043f0466ea58629392b83844d968487122f/docs/archive/merge-notes) restent consultables dans le commit Git qui contient les notes d'origine, sans recopier ces archives dans la documentation active.

> [!IMPORTANT]
> Les droits de redistribution des composants tiers, notamment la provenance
> historique du présentateur graphique, doivent être vérifiés avant publication
> d'une préversion en sources. [Suivi de publication #149](https://github.com/Nabouna32/PS4-Kit/issues/149).
