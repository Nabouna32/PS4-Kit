# 📺 Présentation des images avec VideoOut

> Version : 1.6 | Dernière mise à jour : 2026-12-30 06:09 (Europe/Paris)

## 📌 Résumé

Le [module VideoOut](../gpu/orbis-presenter/) copie les images RGBA dans
deux buffers et les présente dans leur ordre d’arrivée. Un pilote simulé
permet de tester la gestion des délais et des erreurs sur hôte.

## 🧠 Mémoire de relecture

Sur la surface Orbis native, Mesa demande une mémoire cohérente et en cache
pour la destination de la copie GPU vers le tampon relu par le CPU.
Si le masque Vulkan exclut les types en cache, le sélecteur conserve son
repli cohérent. Les surfaces hors écran et les buffers enregistrés auprès
de VideoOut conservent leurs règles. Les applications doivent être reliées
avec la nouvelle bibliothèque statique pour bénéficier du changement.

Après préparation des sources, exécuter
`python3 gpu/test-orbis-readback.py /chemin/vers/mesa-stable`.
Ce test hôte exerce le sélecteur Mesa, le masque et les conditions
d’activation. Sur console, comparer les durées de copie à résolution
identique et surveiller les images périmées, les couleurs et les transitions.
Le type effectivement alloué dépend des propriétés offertes par le pilote.
Voir [le suivi de la relecture](https://github.com/Nabouna32/PS4-Kit/issues/147).

## 🧭 Architecture retenue

| Alternative | Décision |
|---|---|
| Réutilisation du WSI historique du kit | Écartée en raison du risque de réutilisation d’un buffer après expiration du délai GPU. |
| Présentation FIFO par copie RGBA | Retenue comme référence de qualification, avec une seule soumission en attente et deux buffers indépendants des images GPU. |
| Zéro-copie / flip asynchrone GPU | À comparer après preuve matérielle de la synchronisation, de la propriété et du retrait des images. |

La référence de rendu demeure [Mesa EGL/GLES hors écran](mesa-offscreen.md).
Le [WSI Mesa natif](mesa-native.md) utilise ce presenter sans charger
simultanément le WSI historique. Les deux parcours ont des preuves distinctes.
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
- À l’arrêt, le dernier buffer affiché est remplacé par une image vide.
  Le pilote doit confirmer son indice, son numéro et son compteur sous 250 ms.
  Le SDK libère la mémoire uniquement après
  désenregistrement puis fermeture réussis. Une erreur de mapping ou
  d'enregistrement ambiguë peut retenir l'allocation unique ; pas de
  réinitialisation forcée ni d'accumulation de propriétaires.

Toutes les opérations sont sérialisées par l'appelant, y compris les
callbacks (non réentrants). Aucun délai illimité n'est accepté. Le
pont Mesa traduit les échecs en erreurs Vulkan puis EGL et utilise une
attente bornée de la fence GPU. Ne pas ignorer un échec de swap.

Si le pas source égale la largeur utile RGBA, la copie utilise un
seul bloc de la taille de l’image. Avec remplissage, elle ne copie
que les octets utiles de chaque ligne. Les deux chemins conservent
la même attente GPU, la même barrière et les mêmes règles FIFO.

La copie CPU et la barrière sfence sur mémoire write-combining sont un
témoin fonctionnel à qualifier matériellement. Elles ne démontrent ni la
cohérence de cache sur PS4, ni l'ordre de couleurs réel, ni un débit de
60 images/s. Le coût théorique de copie utile à 1080p60 est d'environ
498 Mo/s ; pas de mesure de performance effectuée.

## 🧪 Qualification

Depuis le checkout du kit, utiliser le runtime LLVM 22 et les interfaces C
préparés selon le README, ainsi que l'archive OpenOrbis 0.5.4 verrouillée.

```bash
python3 -B gpu/orbis-presenter/qualify.py \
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

Consulter [la preuve JSON](evidence/orbis-videoout.json) pour les résultats
exacts, empreintes, SHA testé et fournisseurs des imports.

## ⏭️ Suite et limites

Le [raccordement EGL/Kopper et WSI Mesa](mesa-native.md) est compilé
et lié pour Orbis, avec tests du pont sur pilote simulé. La propagation
des erreurs jusque dans eglSwapBuffers reste à exécuter sur cible.
Vérifier la résolution,
le format et la cohérence mémoire, le statut initial, l'arrêt propre et la
libération matérielle (notamment si UnregisterBuffers refuse un buffer
encore affiché). Le dernier buffer est retiré après confirmation de l’image
vide et désenregistrement. La réussite de Close seule ne prouve pas ce retrait.
Tester le rendu hors écran et la présentation séparément. Consigner le résultat de chaque essai sur console.

## ⏱️ Mesurer les étapes sans modifier la présentation

Avec un runtime qui inclut ce diagnostic, définir
`PS4_KIT_PRESENT_TIMING=1` avant d’ouvrir VideoOut. Sans cette variable,
aucun échantillon ni journal ne sont produits. Une ligne au plus toutes
les 60 images confirmées indique les pics d’attente GPU, de copie,
de publication/soumission et d’attente de confirmation. Les champs
`interval_…` donnent les phases de l’image qui termine le plus long
intervalle de confirmation dans la fenêtre. `end_us` appartient à
`CLOCK_MONOTONIC` et permet la comparaison avec le temps de rendu externe.

Ce sont des durées observées par le programme, pas des timestamps du
GPU ni de la dalle. Les champs « compact » et « padded » comptent les
copies confirmées par chemin et indiquent leur maximum sur la fenêtre.
Un maximum à zéro quand aucun échantillon ne correspond indique
une absence de mesure. La phase de copie se termine avant la
publication du tampon ; ne pas la confondre avec le délai de flip. Un intervalle peut inclure une période où le
consommateur n’avait aucune image à envoyer. Comparer des séquences
actives de même durée et de même cadence ; ne pas assimiler un pic
de confirmation à du calcul GPU. Si le relevé d’horloge est invalide,
le diagnostic laisse tomber l’échantillon sans changer la présentation.

### 📊 Calculer la cadence observée

Dans une capture locale d’une seule exécution (64 Kio maximum), garder deux
lignes consécutives du diagnostic autour d’une animation continue :

```bash
python3 -B gpu/orbis-presenter/report_cadence.py capture.log
```

Le rapport calcule les confirmations par seconde uniquement si les numéros
de soumission diffèrent de 60 et si l’horloge avance. Il ignore les ruptures,
les mesures invalides et les lignes étrangères. Une seule fenêtre ne donne
aucune cadence. Écarter les périodes sans demande d’image et ne pas
concaténer les traces de plusieurs exécutions. `hdmi` reste `UNVERIFIED` :
la cadence observée par le programme n’est pas une cadence vue sur la dalle.

## 🧪 Comparer la confirmation du flip

Par défaut, l'échange attend que VideoOut confirme le flip. Définir
`PS4_KIT_PRESENT_DEFER_CONFIRM=1` avant d'ouvrir la surface native pour
un essai comparatif : l'échange rend la main après la fin des écritures GPU,
la copie et la soumission. Le début de l'échange suivant confirme le flip
précédent avant de copier la suite. Il n'y a pas de deuxième flip en vol.
Une confirmation tardive peut donc retarder l'échange suivant, qui
remonte une erreur si le délai expire. L'arrêt ne désenregistre pas
les tampons sans confirmation.

Faire deux essais identiques sans lecture vidéo, à durée d'animation,
résolution et fréquence de sortie identiques. Mesurer les temps
d'échange **et** les intervalles entre images affichées : déplacer une
attente ne réduit pas nécessairement la durée entre deux images.
En mode différé, le temps de confirmation est observé lors de l'appel
suivant, pas nécessairement au moment où le périphérique a affiché
l'image. Un gain HDMI reste à démontrer ; ne pas activer ce mode par
défaut sur la foi de la simulation.

## 🌈 Modes, couleur et cadence

Le [témoin #222](../gpu/test-display.cpp) s’exécute sur hôte via `./ps4-kit check`. Le contrôle avec SDK lie aussi le témoin Orbis à VideoOut. Aucun changement de mode n’est effectué. Les décisions simulées ne sont pas un pilote HDMI.

| Étape | Observation | Limite |
|---|---|---|
| Source | Taille, pas, plage, profondeur, matrice et transfert fournis par le lecteur | Un P010 peut être SDR |
| Rendu | Dimensions de la cible et conversion des plans | Une image UHD peut être réduite |
| Présentateur | Deux tampons 1920 × 1080 A8B8G8R8 sRGB | Pas de voie 10 bits, UHD ou PQ dans ce présentateur |
| Signal HDMI | À observer sur la chaîne physique et dans les informations système | La résolution déclarée ne confirme ni le transfert ni la profondeur |

Sony décrit les prérequis du [HDR10 sur PS4](https://www.playstation.com/fr-fr/support/hardware/ps4-how-to-enable-hdr/) et de la [sortie 2160p sur PS4 Pro](https://www.playstation.com/fr-fr/support/hardware/ps4-pro-4k-and-hdr-guide/). Distinguer modèle standard, Slim et Pro lors du relevé. L’API typée sceVideoOutGetResolutionStatus est liée, structure de 48 octets avec refreshRate à l’octet 16. Conserver la valeur brute tant que son unité est inconnue. Les indicateurs non documentés ne prouvent aucun support HDR. La [sonde de statut écran #629](../samples/display-status-check/README.md) fournit le parcours autonome en lecture seule sur handle détenu, lié en Debug/Release, à tester sans modification HDMI.

### 🧪 Mires numériques

- Rampes de codes SDR en plage pleine et limitée. Les niveaux de noir et blanc limités valent 16 et 235 en 8 bits, 64 et 940 en 10 bits. Les 10 bits réduits vers RGBA8 produisent au plus 256 niveaux par composante.
- Huit barres RGB vérifient les coefficients de luma BT.709 et BT.2020 sans simuler la réponse du téléviseur. Le rouge limité donne 63 contre 74 en 8 bits, 250 contre 294 en 10 bits. Aucune conversion PQ vers SDR implicite.
- À 60 Hz idéaux sur une seconde, une mire 24 images/s tient 12 images sur deux rafraîchissements et 12 sur trois. À 25 images/s, les nombres sont 15 et 10. Les cas 30, 50 et 60 sont également vérifiés. Comparer ensuite les confirmations réelles dans #112.

### 📺 Essai matériel différé

- [ ] Après accord, relever modèle, réglage système, signal indiqué par l’écran et format demandé. Mesurer les confirmations avec la même chaîne HDMI.
- [ ] Comparer rampes, barres, noirs et blancs en SDR. Un mode inconnu reste non vérifié. Refuser toute demande HDR ou UHD du présentateur actuel.
- [ ] Si une voie HDR documentée et un écran compatible deviennent disponibles, vérifier la transition et le retour SDR. Ne déclarer le retour réussi qu’après confirmation de la plage, du transfert, de la profondeur et de la résolution attendus. Relever tout écran noir ou délai anormal.
