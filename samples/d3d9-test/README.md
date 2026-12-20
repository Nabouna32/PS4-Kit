# 🎮 Démonstration Direct3D 9 à deux textures

> Version : 1.3 | Dernière mise à jour : 2026-12-20 22:17 (Europe/Paris)

Un seul affichage contient deux dessins, chacun avec sa propre texture. La
texture est désélectionnée avant `Present` : c’est un témoin du contrat de
rendu différé, pas un test de performances.

## 🖼️ Résultat attendu

- En haut à gauche, un damier noir et blanc fixe.
- Au centre au démarrage, un damier coloré déplaçable avec le stick gauche.
- Croix ramène seulement le damier coloré à sa position de départ.
- Les deux motifs doivent rester distincts en mouvement. Un seul damier,
  une texture identique sur les deux carrés ou une sortie de l’application
  ne valident pas le scénario.

Relever la révision, le profil SDK et l’aspect des deux carrés :
[suivi #105](https://github.com/Nabouna32/ps4-kit/issues/105).
Un objet Orbis compilé ne remplace pas l’essai sur cible.

## ✂️ Essayer le découpage

1. Appuyer sur Croix pour recentrer le damier coloré, puis sur Carré.
2. Le damier coloré doit disparaître à gauche de la ligne médiane,
   mais rester visible à droite. Le damier noir et blanc en haut à
   gauche et le fond animé ne doivent pas changer.
3. Déplacer le damier coloré au stick de part et d’autre de la limite,
   puis appuyer de nouveau sur Carré. Le damier doit redevenir entier
   sans que le mouvement s’interrompe.

Relever le commit du témoin et du SDK ainsi que chaque observation.
Le scénario reste à valider sur matériel dans [#91](https://github.com/Nabouna32/ps4-kit/issues/91).

## 🌓 Essayer la transparence

1. Appuyer sur Triangle. Si le format de présentation le permet, le fond
   doit apparaître à travers le damier coloré. Le mélange est actif pour
   les deux dessins : le damier noir et blanc reste opaque car sa
   texture X8 ignore l’octet X, mis à zéro dans le témoin.
2. Appuyer de nouveau sur Triangle : le damier coloré doit redevenir opaque.
3. Si le journal annonce que le format ne prend pas le mélange alpha en
   charge, noter « indisponible » plutôt que conclure à une régression.

La couleur exacte de mélange est à vérifier sur la cible ; les tests hôtes
vérifient les commandes et les facteurs, pas le résultat à l’écran.

## Topologies prises en charge

Le wrapper DrawPrimitiveUP reçoit un **nombre de sommets**, pour
les listes et les bandes de triangles. La liste requiert un multiple
de trois, la bande au moins trois sommets. La bande est convertie
dans le tampon borné du pipeline actuel et conserve le sens des faces.
Les pointeurs nuls et listes incomplètes sont refusés avant copie.
Le test hôte couvre l’ordre des sommets ; le rendu matériel reste à vérifier.

## Première lecture des textures

Les textures du témoin sont immuables après leur création. Avant leur
premier dessin, le module enregistre la transition Vulkan de l’image
initialisée par le CPU vers le mode lu par le shader. La transition
n’est validée qu’après une soumission réussie ; les dessins suivants
sur la même file ne la répètent pas. Les essais hôte vérifient également
l’ordre et l’échec de soumission, sans prouver l’apparence sur télé.

La création refuse les dimensions incohérentes et les dispositions
mémoire impossibles avant la copie. Si Vulkan échoue avant de livrer
la texture, les ressources déjà créées sont rendues au pilote.
