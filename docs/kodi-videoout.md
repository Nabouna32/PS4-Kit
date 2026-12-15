# 🎨 Présentation VideoOut — candidat Kodi

> Version : 1.0 | Dernière mise à jour : 2026-12-15 02:58 (Europe/Paris)

## 📌 Résumé

Le presenter [gpu/kodi-presenter](../gpu/kodi-presenter/) est une première
implémentation indépendante du contrat de scanout de Kodi. Il ne remplace
pas encore le WSI de Mesa : il est compilé et lié, et le même adaptateur
est testé sur l'hôte contre un pilote simulé.

## 🧭 Architecture retenue

| Alternative | Décision |
|---|---|
| Réutilisation du WSI historique du kit | Écartée pour Kodi : timeouts suivis de réutilisation, échec GPU ignoré, provenance à clarifier. |
| Présentation FIFO par copie RGBA | Retenue comme référence de qualification, avec une seule soumission en attente et deux buffers indépendants des images GPU. |
| Zéro-copie / flip asynchrone GPU | À comparer après preuve matérielle de la synchronisation, de la propriété et du retrait des images. |

La référence de rendu demeure [Mesa EGL/GLES hors écran](kodi-mesa-offscreen.md).
Le futur WSI Mesa devra appeler ce presenter, sans charger simultanément
le WSI historique. Aucune modification du WSI ni de Mesa existants dans ce lot.
Code nouveau MIT ; seules les déclarations publiques OpenOrbis de l'archive
verrouillée sont utilisées. Aucun code du WSI à provenance incertaine n'est
recopié, aucun binaire SDK n'est publié.

## 🔧 Contrat de propriété

- Le premier profil est fixe : RGBA8, 1920 × 1080, VSYNC/FIFO, deux slots
  VideoOut, une allocation directe de 16 Mio au total, avec alignement 2 Mio.
- L'ouverture exige un état initial idle et un index courant -1 ; c'est une
  hypothèse conservatrice de qualification à vérifier sur la cible, pas une
  garantie de comportement de tous les firmwares.
- La source est un readback indépendant et borné (taille, pitch, absence
  d'alias avec les slots). La fonction de complétion GPU doit retourner
  zéro seulement après la fin des écritures et garantir la lisibilité CPU.
- Un seul flip peut être en attente. L'indice et la séquence doivent
  correspondre exactement, le compteur progresser d'une unité et les deux
  compteurs pending être nuls. Sinon l'ancienne image reste réservée.
- Une erreur de soumission peut être ambiguë : la réservation est effectuée
  avant l'appel ; aucune nouvelle soumission ni réutilisation après échec.
- Un résultat OK de present signifie soumis, jamais affiché. poll confirme
  l'affichage ; wait applique un délai fini sans modifier la propriété sur
  timeout. Les erreurs natives sont accessibles via kp_videoout_error.
- stop interdit les nouvelles images et n'autorise la libération qu'après
  désenregistrement puis fermeture réussis. Une erreur de mapping ou
  d'enregistrement ambiguë peut retenir l'allocation unique ; pas de
  réinitialisation forcée ni d'accumulation de propriétaires.

Toutes les opérations sont sérialisées par l'appelant, y compris les
callbacks (non réentrants). Aucun délai illimité n'est accepté. Le
raccordement Mesa devra traduire les résultats en erreurs Vulkan puis EGL
et garantir le délai de la fence GPU ; ne pas ignorer un résultat de swap.

La copie CPU et la barrière sfence sur mémoire write-combining sont un
témoin fonctionnel à qualifier matériellement. Elles ne démontrent ni la
cohérence de cache sur PS4, ni l'ordre de couleurs réel, ni un débit de
60 images/s. Le coût théorique de copie utile à 1080p60 est d'environ
498 Mo/s ; pas de mesure de performance effectuée.

## 🧪 Qualification

Depuis le checkout du kit, utiliser le runtime LLVM 22 et les interfaces C
préparés selon le README, ainsi que l'archive OpenOrbis 0.5.4 verrouillée.

```bash
python3 -B gpu/kodi-presenter/qualify.py \
  --runtime "$RUNTIME" --c-inputs "$C_INPUTS" \
  --openorbis-archive "$OPENORBIS" --output "$OUTPUT"
```

OUTPUT doit être neuf. Le script vérifie les sources commitées, le SDK et
les entrées de lien verrouillées. Les tests hôte utilisent GCC 15 avec
AddressSanitizer et UndefinedBehaviorSanitizer : Clang 22 est installé
sans ses bibliothèques de sanitizer hôte. Aucun outil n'est installé par
le script. Les déclarations sont celles des en-têtes OpenOrbis vérifiés.

Les tests exécutent le vrai coeur et le vrai adaptateur contre une fixture
de pilote, notamment les échecs ambigus de register/submit, les délais,
les indices/séquences erronés, les conflits de propriétaire, la copie par
ligne et la fermeture. La compilation cible utilise Clang/LLVM 22.1.2
avec wchar_t 16 bits. Le lien diagnostic contient les fonctions du presenter,
mais son main ne les appelle pas ; aucun ELF cible n'est exécuté.

Consulter [la preuve JSON](evidence/kodi-videoout.json) pour les résultats
exacts, empreintes, SHA testé et fournisseurs des imports.

## ⏭️ Suite et limites

Le [raccordement EGL/Kopper et WSI Mesa](kodi-mesa-native.md) est compilé
et lié pour Orbis, avec tests du pont sur pilote simulé. La propagation
des erreurs jusque dans eglSwapBuffers reste à exécuter sur cible.
Vérifier la résolution,
le format et la cohérence mémoire, le statut initial, l'arrêt propre et la
libération matérielle (notamment si UnregisterBuffers refuse un buffer
encore affiché). Ne pas supposer que Close suffit ni inventer un flip blank.
Tester le rendu hors écran et la présentation séparément. La sonde native
sur console personnelle reste conditionnée au scénario et au déploiement
autorisés du laboratoire Kodi (#237, #274, #272). Pas de validation TV,
de packaging ni de promotion du SDK par cette seule PR.
