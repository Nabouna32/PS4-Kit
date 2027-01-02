# 📚 Documentation PS4 Kit

> Version : 1.39 | Dernière mise à jour : 2027-01-02 16:12 (Europe/Paris)

[Accueil](../README.md) · [Changements](../CHANGELOG.md) · [Préparation de la préversion](https://github.com/Nabouna32/PS4-Kit/issues/149) · [À tester](a-tester.md)

Commencez par le [premier exécutable](profil-llvm22.md), puis [intégrez le SDK](integration.md) à votre application. Graphisme, médias et fournisseurs facultatifs s'ajoutent selon vos besoins.

## 📊 État actuel du Kit

**Préversion en sources, SDK binaire non publié.** Les versions et contraintes exactes du SDK sont dans le [guide SDK](sdk-llvm22.md#-export-réellement-consommé). L'état des fournisseurs est consultable depuis le registre du Kit, sans maintenir une seconde liste de versions :

```bash
./ps4-kit info
./ps4-kit source --list
```

| Domaine | Référence canonique |
|---|---|
| Socle C/C++, runtime et capacités natives | [SDK](sdk-llvm22.md) · [Capacités Orbis](capacites-orbis.md) |
| Audio | [Audio et codecs](audio.md) |
| Vidéo et disques | [Codecs, conteneurs et lecteurs](video-codecs.md) |
| Images et typographie | [Images, polices et glyphes](images.md) |
| Graphismes | [EGL natif](mesa-native.md) · [VideoOut](videoout.md) |
| Réseau | [Contrats et limites](network-contract.md) |
| Bibliothèques, données et compression, Python | [Catalogue des fournisseurs](fournisseurs.md) |

> [!NOTE]
> Les tests hôte et les liaisons Orbis Debug/Release ne prouvent pas le fonctionnement sur console. Les essais matériels et les limites sont suivis dans [la grille de qualification](a-tester.md). Ne pas déduire une qualification d'une bibliothèque simplement référencée dans le catalogue. Le Kit vise les applications ordinaires, sans contournement de protections.

Les [issues ouvertes](https://github.com/Nabouna32/PS4-Kit/issues?q=is%3Aissue+is%3Aopen) contiennent les chantiers et les critères de fin. Les versions, recettes et preuves restent dans leurs guides respectifs.

## 🧭 Guides par usage

| Je veux… | Lire |
|---|---|
| Choisir les interfaces natives | [Capacités Orbis et preuves](capacites-orbis.md) |
| Examiner les volumes en lecture seule | [Guide applicatif](volumes.md) |
| Mesurer les files audio | [Guide applicatif](audio.md) |
| Gérer suspension et reprise | [Guide applicatif](lifecycle.md) |
| Gérer les entrées | [Entrées et manettes](entrees-orbis.md) |
| Intégrer le SDK à une application | [Intégration CMake](integration.md) |
| Choisir les fournisseurs facultatifs | [Catalogue par domaine](fournisseurs.md) |
| Compiler avec PS4 Kit | [Premier exécutable](profil-llvm22.md) · [Construire un export](sdk-llvm22.md) |
| Comprendre le rendu natif ou hors écran | [EGL natif](mesa-native.md) · [Rendu hors écran](mesa-offscreen.md) |
| Utiliser la présentation sur PS4 | [VideoOut et durée de vie des images](videoout.md) |
| Qualifier les codecs et la 4K | [Parcours vidéo](video-codecs.md) |
| Travailler sur les surfaces ou les performances | [Plans NV12](nv12.md) · [Mesures GPU](gpu-thread-performance.md) |
| Actualiser l’export SDK | [Synchronisation à la demande](sdk-llvm22.md#-mise-à-jour-à-la-demande) |

## 🔧 Contrats spécialisés

| Besoin | Guide |
|---|---|
| Budgets CPU, mémoire et E/S | [Ressources](resource-budget.md) |
| Saisie Unicode et dialogues | [Dialogues](dialog-contract.md) |
| Sauvegardes par utilisateur | [Sauvegardes](save-contract.md) |

## 🔍 Que vérifie chaque étape ?

| Étape | Résultat attendu |
|---|---|
| `./ps4-kit check` | Tests du runtime sur PC. |
| `./ps4-kit check /chemin/vers/export` | Contrôle supplémentaire de compilation et de lien avec cet export. |
| Sonde EGL hors écran | Vérification du chemin de rendu sans présentation à l’écran. |
| Essai sur console | Observation limitée au matériel, à la révision et au scénario exécutés. |

Les [rapports techniques](evidence/) identifient les révisions contrôlées. La création d’une sonde ne démontre pas son exécution.
