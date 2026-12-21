# 🎞️ Videodec2 AVC pour Orbis

> Version : 1.1 | Dernière mise à jour : 2026-12-21 09:38 (Europe/Paris)

## 📌 Résumé

Interface C optionnelle utilisable en C++ avec les pilotes LLVM 22. Le lecteur garde la main sur les allocations, les horodatages, la synchronisation et la restitution des surfaces. Le kit fournit les déclarations, les contrôles de disposition et la copie NV12 compacte.

## 🔧 Intégration

Dans les exports issus de #208, `<orbis/Videodec2.h>` redirige vers le contrat typé unique. Les déclarations sans paramètres de OpenOrbis 0.5.4 pour HEVC et Reset sont retirées faute de signature validée. Recréer le SDK et les objets. Avec un ancien export, inclure uniquement le fichier du kit.

Inclure `<ps4-kit/videodec2.h>` depuis un nouvel export. Ajouter `-lSceVideodec2 -lSceSysmodule` après les objets avec les pilotes du kit ou utiliser CMake avec la toolchain de cet export.

```cmake
find_package(PS4Kit CONFIG REQUIRED)
target_link_libraries(player PRIVATE PS4Kit::Videodec2)
```

La cible est facultative en Debug comme en Release. Aucun besoin de Mesa pour le décodage. La recette vérifie l’interface de liaison issue de l’archive OpenOrbis 0.5.4 verrouillée. Aucun binaire système fourni par ce dépôt. Voir les [sources de la sonde](../samples/videodec2-check/README.md) et les [preuves matérielles historiques](https://github.com/Nabouna32/PS4-Kit/issues/93).

## 🔄 Cycle de vie

1. Charger le module `PS4_KIT_VD2_MODULE` via Sysmodule. Vérifier chaque code de retour, initialiser les structures à zéro puis renseigner leur champ `size`.
2. Interroger la mémoire de calcul et allouer la file. Interroger la mémoire du décodeur avec la configuration AVC, respecter les tailles et alignements retournés avant création. Voir [allocation et destruction](../samples/videodec2-check/decoder.inc) et [file](../samples/videodec2-check/main.c).
3. Soumettre des unités AVC avec PTS, DTS et identifiant. Le témoin conserve les entrées immuables jusqu’à destruction. Distinguer une surface acceptée (`accepted`) d’une image disponible (`valid`). Une surface acceptée reste indisponible jusqu’au retour de sa propre adresse. Refuser les adresses inconnues ou déjà rendues et arrêter si le pool est épuisé.
4. Valider la disposition avant synchronisation CPU. Copier puis synchroniser la restitution et vérifier les informations AVC et le PTS avant réutilisation. Voir la [séquence de référence](../samples/videodec2-check/picture.inc). Vider avec Flush, détruire le décodeur puis libérer les dépendances dans l’ordre inverse. En cas de propriété incertaine, isoler les ressources et signaler l’erreur.
5. Pour le premier parcours, conserver quatre surfaces et une copie initiale. La capacité du pool appartient à l’application.

## 📐 Copie NV12

Après identification de la surface et synchronisation de la mémoire, avec une destination distincte et accessible en écriture, pour une image AVC progressive sans décalage gauche ou haut :

```c
if (!ps4_kit_vd2_copy_nv12(&picture, capacity, 1920, 1080, 1088, dst, dst_bytes))
    return -1;
```

`capacity` est la capacité réelle de cette surface. La fonction renvoie 1 après copie et 0 sur disposition ou tailles invalides. Le pas est `stride` en octets, ou `pitch` si le premier est nul. UV commence après les 1088 lignes codées. La destination contient 1080 lignes Y puis 540 lignes UV de 1920 octets, soit 3 110 400 octets. L’aide ne synchronise ni ne libère la mémoire. Utiliser `ps4_kit_vd2_valid_nv12` avant tout accès à la surface.

## 🧪 Limites

Les contrôles locaux couvrent le lien et la copie. Ils ne prouvent ni lecture prolongée ni recherche temporelle, reprise, changement de format, flux entrelacés, 4K ou autres codecs. Les essais suivants se feront en lecture applicative. Comparer les erreurs, PTS, images perdues, occupation des surfaces et mémoire. Ne pas extrapoler les mesures de la sonde à un lecteur complet.
