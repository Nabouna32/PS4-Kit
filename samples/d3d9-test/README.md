# 🎮 Démonstration Direct3D 9 à deux textures

> Version : 1.0 | Dernière mise à jour : 2026-12-20 13:40 (Europe/Paris)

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
