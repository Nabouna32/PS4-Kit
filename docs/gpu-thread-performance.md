# Coût CPU du thread de rendu sur PS4 (Jaguar + RADV)

> Version : 1.0 | Dernière mise à jour : 2026-12-18 13:44 (Europe/Paris)

Résultats de Crema (Cemu, CEMUPS4), utiles aux portages dont le thread de rendu enregistre de nombreux draws Vulkan. « Mesuré » signifie mesuré sur console (PS4 de base, .90) ; « pas encore mesuré » désigne un changement compilé en attente d'un essai sur console. Les jeux Xbox 360 recompilés avec ReXGlue (processeur de commandes, présentation, requêtes d'occlusion, Unreal Engine 3) sont décrits dans [la page dédiée](rexglue-ports.md).

## 📊 Répartition du temps du thread de rendu (mesuré)

Breath of the Wild, monde ouvert, 2026-11-12 (Crema Lab 03.32) : environ 4 600 draws par frame, 93 000 par seconde, 6,2 µs par draw sur le thread de rendu (`LatteThread`), occupé à 99–100 % pour 20,7 FPS. Échantillonnage du kit (`runtime/ps4_sampler.cpp`) sur ce thread, en jeu uniquement :

| Partie | Part |
|---|---:|
| RADV/Mesa (draw, liaison de pipeline, émission d'état, jeux de descripteurs) | 27 % |
| Cache de buffers de l'émulateur et envoi des uniformes | 14 % |
| Backend Vulkan de l'émulateur | 13 % |
| Analyse des buffers de commandes GPU du jeu | 13 % |
| Textures (recherches, hachage des changements, copies) | 13 % |
| Bibliothèque système (dont 3,7 % pour `sched_yield` dans la boucle d'attente) | 6 % |
| `memcpy` / `memset` / `bcmp` | 5 % |

- `vkCmdDrawIndexed` coûte à lui seul environ 2 µs par draw sur un Jaguar à 1,6 GHz. Dans RADV, le temps est réparti : `radv_emit_all_graphics_states` 7,3 % (sur ses 35 Kio, sans point chaud), `radv_CmdDrawIndexed` 3,3 %, `radv_CmdBindPipeline` 3,0 %, `radv_bind_descriptor_sets` 2,2 %, liaisons de shaders environ 3 %.
- Mesa est déjà compilé avec `-O3 -march=btver2 -DNDEBUG` (Meson `buildtype=release`). Les options du compilateur n'apportent donc plus de gain évident. LTO est impossible avec le `ld.lld 12` de PacBrew, qui ne sait pas lire le bitcode Clang 21.
- `use_global_bo_list` est actif (`ac_drm_query_has_vm_always_valid` le définit dans `ac_ps4_drm.c`) : la liaison des jeux de descripteurs ne hache pas les BO dans une liste propre à chaque command buffer.
- RADV conserve l'état non dynamique d'un pipeline dans l'état dynamique du command buffer : `radv_bind_graphics_pipeline` le copie et le compare à chaque changement de pipeline ; le draw suivant réémet les différences. Une application qui utilise peu d'états dynamiques paie ce coût à chaque changement de pipeline.
- Chaque `vkCmdBindDescriptorSets` avec offsets dynamiques construit un descripteur de buffer de 16 octets par offset (`ac_build_raw_buffer_descriptor`), puis le draw suivant les téléverse (`radv_flush_dynamic_descriptors`) et réémet les pointeurs user-data. Le coût par offset est faible, mais l'opération se produit presque à chaque draw lorsque les uniformes changent.

Avec un profil aussi réparti, aucune correction isolée ne supprime un tiers du temps du thread.

## 🧵 Enregistrement des commandes Vulkan sur un second thread (mesuré)

Dans `VulkanDriverThread.cpp`, Crema copie les arguments de chaque appel `vkCmd*` du thread de rendu dans un anneau mono-producteur de 4 Mio ; un thread « driver » effectue ensuite les vrais appels. Une synchronisation précède submit, present, wait, les appels aux command pools, chaque destruction/libération et les commandes rares avec chaînes `pNext`.

- Le mécanisme fonctionne comme prévu : le temps par draw du thread de rendu passe de 6,9 à 3,5 µs ; le thread est inactif 31 % du temps au lieu de ne jamais l'être.
- BotW ralentit pourtant (17–19 FPS au lieu de 19–20), car les threads CPU émulés sont eux aussi à la limite. Un cœur Jaguar attribué au thread driver est retiré aux autres threads occupés. Le déport n'est utile que si le thread de rendu est l'unique limite.
- Le mécanisme est donc choisi à l'exécution (« Auto »), une fois par seconde à la frontière d'une frame :
  - après 4 secondes occupées (thread inactif moins de 5 %), activation d'un essai : 1 s de stabilisation, puis 4 s de mesure ;
  - conservation uniquement si le nombre de frames augmente d'au moins 3 %, sinon désactivation et nouvel essai après 1, 2, 4 puis 8 minutes ;
  - lorsqu'il est actif, un essai sans le thread driver est effectué toutes les 90 s.
  
  La désactivation attend que l'anneau soit vide, puis repasse aux appels directs (les hooks transmettent directement lorsque le drapeau local au thread est désactivé). Un portage à 60 FPS dispose de temps libre sur le thread de rendu et ne déclenche donc jamais ce mécanisme.

  Mesure BotW monde ouvert, Crema Lab `109ee892`, 2026-11-14 : thread driver actif, le thread de rendu descend à 2,9 µs par draw et 40 % d'inactivité, mais le jeu reste à 21,5–22,5 FPS ; désactivé, 22,7 FPS à 6,2 µs et 1 % d'inactivité. Le contrôle automatique à 90 s l'a désactivé ; un essai ultérieur perd 6 % et est abandonné. Le thread de rendu a ensuite 11–14 % d'inactivité alors que le thread principal CPU émulé (87 % d'utilisation, cœur 2 à 100 %) devient la limite. Libérer le thread de rendu n'améliore les FPS que s'il était seul limitant.
- Crema Lab v03.35 (2026-11-15, BotW monde ouvert, 30 minutes) : Auto l'active après la première période chargée et le conserve à chaque contrôle de 90 s : 25,7–26,8 FPS avec, 23,0–24,4 sans ; thread de rendu à 3,1 µs par draw et 33–35 % d'inactivité. Même jeu et mêmes réglages, conclusion différente du 14 novembre : les optimisations CPU intervenues entre-temps ont déplacé la limite. Un choix fixe activé/désactivé aurait été mauvais l'un des deux jours.

## 🧠 Données écrites par un autre cœur (pas encore mesuré)

L'instruction la plus coûteuse de l'analyseur de commandes était la lecture de l'en-tête de chaque paquet : le thread principal du jeu écrit le buffer de commandes sur un autre cœur juste avant. Le thread de rendu attend donc la ligne de cache, particulièrement coûteuse entre les deux modules de quatre cœurs. L'analyseur lit dans l'ordre ; `_mm_prefetch(next + 384, _MM_HINT_T0)` après chaque paquet demande les lignes avant leur utilisation. Un prefetch ne déclenche pas de faute, même au-delà de la fin du buffer.

## 🌳 Caches de recherche devant les arbres (pas encore mesuré)

Une table directe « dernière réponse par page » placée devant un arbre d'intervalles répondait à 99 % des recherches sur écran fixe, mais seulement 73 % en monde ouvert. Deux causes :
1. 1 024 entrées pour des pages de 1 Kio entrent en collision tous les Mio ;
2. un compteur global de génération, incrémenté à chaque suppression, rendait toutes les entrées périmées alors que les plages changent constamment dans un jeu en streaming.

La solution actuelle utilise 4 096 entrées ; chaque suppression invalide uniquement les entrées correspondant aux pages de la plage supprimée (une indication pour une plage était posée pour une adresse située à l'intérieur). Toute suppression doit passer par cet unique helper, sinon un pointeur périmé peut être utilisé après la destruction de son objet.

## 🎮 Jeux qui changent d'état presque à chaque draw (mesuré : Donkey Kong Country: Tropical Freeze)

DKC: Tropical Freeze, Crema Lab `109ee892`, 2026-11-14 : 60 FPS, environ 20 000 draws/s, mais 104 252 draws répartis en 85 675 « runs » (un run = draws sans changement d'état entre eux ; BotW en compte 3,5 par run). Presque chaque draw suit le chemin complet de préparation : coût de 13 µs sur le thread de rendu, soit deux fois BotW (6,2 µs). Le thread de rendu reste pourtant inactif 43–54 % du temps ; le cœur émulé le plus occupé tourne à environ 80 %. Ces jeux nécessitent d'optimiser le chemin par run, pas seulement le chemin rapide entre deux draws.

Dans le profil du temps occupé du thread de rendu, le coût individuel le plus élevé est le traitement de la file d'invalidation du cache de données du jeu : 4,7 % de tous les échantillons (environ 11 % du temps occupé). Chaque page de 1 Kio invalidée parcourait seule l'arbre d'intervalles, alors que les jeux invalident des buffers entiers. Les pages sont désormais triées et regroupées en plages, avec une seule recherche dans l'arbre par plage. C'est strictement équivalent, car l'invalidation ne fait qu'élargir une plage alignée sur les pages (Crema Lab `009b9fa9`, pas encore mesuré).

## 🧱 Accès direct aux buffers et raison du blocage

Cemu amont possède un mode où la mémoire Wii U est importée comme un unique buffer Vulkan (`VK_EXT_external_memory_host`) ; les draws lisent directement les données de vertex et d'uniformes, sans cache de buffers. Sur PS4, la mémoire invitée est déjà de la mémoire directe (WB onion) et les adresses GPU sont des adresses CPU. Le `ac_drm_create_bo_from_user_mem` du kit renvoie `ENOSYS`, bien que RADV annonce l'extension (`has_userptr`).

Le mécanisme pourrait fonctionner en mappant les pages lisibles par le GPU et en utilisant le pointeur comme adresse GPU. Le blocage est toutefois la correction, pas la PS4 : les horodatages de retrait GPU (`EVENT_WRITE_EOP`) sont écrits lorsque le thread de rendu analyse les commandes, pas lorsque le GPU PS4 a terminé. Le jeu pourrait donc écraser des buffers que le GPU n'a pas encore lus. Il faudrait attendre les fences GPU PS4 avant d'écrire ces horodatages. Le mode reste commenté en amont.

## 🧮 Côté CPU émulé (BotW mesuré, Crema Lab 009b9fa9)

Monde ouvert à 23,8–24,0 FPS ; thread principal du jeu à 87 %, cœur émulé 2 bloqué à 100 %. Sur le thread hôte de ce cœur : code du jeu recompilé 70 %, dispatch HLE environ 6 %, et 4,9 % en attente active dans la boucle `pause` du verrou du scheduler, en attendant qu'un autre cœur le libère. Ce verrou global est pris à chaque changement de thread invité, événement, message, mutex et lors de chaque vérification par `OSYieldThread` de la file d'exécution de son cœur. Les boucles d'attente de BotW cèdent la main des dizaines de milliers de fois par seconde.

Désormais, le yield consulte d'abord la file d'exécution sans verrou (la mémoire invitée n'est jamais libérée, donc une lecture concurrente est sûre ; une réponse périmée ne coûte qu'un yield), puis conserve la consultation verrouillée comme repli en cas de parcours anormalement long (Crema Lab `dda7e4e5`, pas encore mesuré). Leçon générale : sur Jaguar, un verrou global pris très fréquemment par plusieurs cœurs coûte plus en attente que le verrou lui-même ; sortir du verrou les lectures qui ne servent qu'à choisir une indication.

Limite du profileur : lorsqu'il est actif, chaque appel HLE passe par un chemin chronométré (`PPCInterpreter_callHLETimed`), qui consomme 10–17 % d'un cœur. Les coûts HLE semblent donc supérieurs à ceux du jeu normal.

## 🧩 Conventions d'appel des helpers du JIT (compilé, pas encore mesuré)

Cemu déclare ses helpers de recompilation avec `ATTR_MS_ABI` (convention Windows x64), de sorte que le code généré les appelle de la même façon sur tous les OS. Compilé pour PS4 (SysV), un helper de cette convention qui appelle du code ordinaire doit sauvegarder et restaurer lui-même XMM6–XMM15, RSI et RDI : 20 opérations mémoire vectorielles par appel.

L'entrée HLE (`PPCRecompiler_virtualHLE`, chaque appel OS invité : plusieurs centaines de milliers par seconde sur un cœur occupé) le montrait : 6,2 % du cœur principal de BotW dans cette fonction, surtout prologue et épilogue. Dans le code généré, un appel HLE est toujours suivi d'un saut par la jump table vers un segment qui recharge ses registres depuis l'état CPU ; les registres XMM n'ont donc pas à être conservés. Crema appelle maintenant une entrée SysV à cet endroit (arguments dans RDI/RSI). R14, qui contient le pointeur de pile pendant l'appel, est préservé par l'appelé dans les deux conventions (Crema Lab v03.34, MD5 `f7bd85c7`).

Mesure BotW monde ouvert avec profileur actif : l'entrée HLE passe de 6,2 à 3,2 % du cœur principal (2,2 % au lieu de 3,6 % sur le cœur 2), et l'attente active du verrou scheduler sur le cœur 2 passe de 5,8 à 2,0 % après la lecture sans verrou du yield. Les helpers appelés au milieu du code généré (`PPCRecompiler_GetTBL/GetTBU` de `mftb`) paient toujours ce coût : l'allocateur de registres peut compter sur la survie de XMM6–15 ; leur modification exige aussi de changer la liste call-clobber de l'allocateur. Tout portage dont le JIT appelle des helpers MS-ABI depuis du code SysV paie le même coût.

## 🔁 Appariement CALL/RET pour les retours hors ligne du JIT (compilé, pas encore mesuré)

Le recompileur de Crema (« Guest Returns: Predicted ») transforme les appels invités en CALL hôtes et les retours invités en RET, afin que le processeur prédise les retours via son Return Stack Buffer. Un appel invité vers un stub d'import OS est aussi un CALL, mais le stub sortait par un JMP indirect via la jump table : l'entrée de pile de retour n'était jamais dépilée. Chaque appel OS (plusieurs centaines de milliers par seconde) décalait donc le prédicteur d'une entrée et les retours suivants étaient mal prédits.

Désormais, le stub sort comme un `blr` invité : adresse invitée suivante dans EDX, puis RET. Les sites de retour vérifient EDX par rapport à leur propre adresse ; un RET qui ne correspond pas au retour invité attendu passe par la jump table (Crema Lab v03.35, MD5 `55881e70`). Tout JIT qui transforme les appels invités en CALL hôtes doit quitter chaque routine appelée par RET, sinon le prédicteur de retour se désynchronise.

Mesure avec le profil d'échantillonnage v03.34 et le premier lancement v03.35 (2026-11-15, BotW monde ouvert, profileur actif) : 25,7–26,4 FPS pendant 30 minutes, contre 24,2–24,7 avec v03.34. Mesure non isolée : v03.35 réduit aussi le coût du profileur et le thread driver est resté actif pendant toute la session.

## 🧠 Répartition du temps d'un cœur émulé : cœur 2 de BotW (mesuré, v03.34)

Thread hôte du cœur 2 : 68,5 % de code du jeu recompilé, 26 % de code Crema, 5,6 % système. Le code du jeu est réparti sur 2 127 fonctions, mais quatre représentent 16 % du cœur : helpers C++ de construction/destruction de tableaux (boucle appelant le constructeur d'élément via `bctrl`) et constructeur/destructeur d'un objet de 8 octets (ils écrivent deux mots de vtable). Le surcoût de la boucle est deux fois celui du constructeur : registres invités sauvegardés dans l'état CPU avant chaque appel, puis rechargés après. Vient ensuite une boucle de comparaison d'octets (`strcmp` inline). Sur ce cœur, RadarMgr consomme 22 % et est prêt 76 % du temps ; les 15 autres threads se partagent le reste. Les yields qui ne trouvent aucun autre thread retournent immédiatement (v03.34) : il s'agit donc de vrai travail.

## ↗️ Encodage des sauts sur Jaguar : relaxation des branches (compilé, pas encore mesuré)

Le backend x86 de Cemu amont émet chaque saut entre blocs d'une fonction sous forme Jcc de 6 octets (JMP de 5 octets), puis le réécrit en Jcc de 2 octets suivi d'un NOP de 4 octets si la cible est proche. La taille reste identique et une instruction supplémentaire est décodée sur le chemin sans saut ; Jaguar en décode deux par cycle.

Crema génère maintenant chaque fonction deux fois : premier passage identique à l'ancien ; second passage, les sauts dont la cible était à moins d'un octet de distance dans le premier passage sont émis dans leur vraie forme de 2 octets (JMP compris, que l'amont ne raccourcissait jamais). Le second passage ne fait que retirer des octets ; le déplacement d'un saut ne couvre que le code entre lui et sa cible, donc tout saut de ce type reste atteignable. Un contrôle revient au premier passage si ce n'est pas le cas.

Autre optimisation : lorsqu'un `SUB R12D, n` de comptage de cycles précède immédiatement son test dans le même bloc, le test devient `JS` sur les flags du SUB plutôt que `BT R12D, 31` puis `JC` (les sauts n'atterrissent qu'au début des blocs).

BotW, 71 962 fonctions : 97,50 Mio de code x86 deviennent 96,05 Mio (-1,5 %), sans changement du temps de compilation. Une boucle d'octets serrée passe de 15 à 13 instructions par itération. Tests PC : programmes aléatoires et 3 000 exécutions chaînées de vraies fonctions BotW, résultats identiques avec et sans l'optimisation (Crema Lab v03.36, MD5 `48f5a9f6`).

## 🧮 Réécritures de registres dans les boucles (compilé, pas encore mesuré)

L'allocateur de registres de Cemu conserve un registre invité dans un registre hôte entre les blocs et ne le réécrit en mémoire qu'à la sortie de sa plage de vie. Il ne déplace cette écriture depuis l'instruction qui modifie la valeur jusqu'à la fin de la plage (hors boucle) que s'il peut comptabiliser tous les blocs successeurs. Un successeur sans plage pour le registre était considéré comme inconnu ; l'écriture restait donc dans la boucle.

Dans la boucle `strcmp` de BotW, cela provoquait une écriture à chaque itération car la valeur reste vivante après la boucle et rejoint du code avec des sorties. Deux changements :
- Un successeur qui écrase le registre avant toute lecture, tout appel ou toute sortie n'a pas besoin de sa valeur : il est ignoré.
- Tout autre successeur sans plage reçoit l'écriture à la fin du morceau de plage qui le précède, comme l'allocateur le fait déjà pour une plage qui continue. Le déplacement n'est fait que s'il est moins coûteux (sortie d'une boucle plus profonde) ; à profondeur identique, chaque chemin écrit toujours une fois et le code ne ferait que grossir.

La boucle passe de 15 à 12 instructions par itération. Le code BotW augmente de 0,14 %, à cause des écritures auparavant dupliquées à plusieurs sorties. Tests PC : programmes aléatoires dans six modes (points d'entrée supplémentaires, code tronqué, 8 registres) identiques. Exécutions BotW chaînées (deux seeds, 14 000 runs) : les 7 663 terminées sont identiques ; les 80 interrompues par une faute diffèrent uniquement par des valeurs de registres pas encore écrites au moment de la faute, avec les mêmes écritures mémoire (Crema Lab v03.36, MD5 `48f5a9f6`).

## 🔬 Composition du code chaud d'un JIT (mesuré, BotW sur PS4 Pro, Crema Lab v03.48)

Le profileur extrait le code x86 de la console pour les 60 fonctions recompilées les plus occupées, avec leurs nombres d'échantillons (`hotfuncs.bin`). Désassemblage Capstone, pondéré par les échantillons :
- 35 % de chargements et écritures du fichier de registres émulés (20 % d'écritures, 15,5 % de lectures), répartis sur de nombreux registres invités : r3, LR, r0, octets cr0 et r1 en tête, chacun sous 4 % de toutes les instructions ;
- 14 % de déplacements de registres, 7,7 % pour la soustraction du compteur de cycles à chaque bloc ;
- environ 26 % pour les opérations arithmétiques, comparaisons et accès mémoire réels du programme invité ;
- seulement environ 2 % de virgule flottante (arrondi simple précision 1,5 %), malgré le jeu 3D.

Jaguar émet deux instructions par cycle, donc ce surcoût coûte du temps. Il provient surtout des appels et retours (arguments, LR, helpers de prologue) ; aucun registre isolé ne mérite d'être réservé dans un registre hôte.

## ⚡ Versions natives des routines de bibliothèques invitées les plus chaudes (compilé et testé PC, v03.49)

Les fonctions les plus chaudes comprenaient des routines de bibliothèque liées au jeu en code PowerPC : division non signée 64 bits de GHS (90 % de ses échantillons dans une boucle décalage-soustraction de 64 étapes, alors que x86 le fait avec un seul `div`) et CRC32 de chaîne de Nintendo sead (un octet par boucle). Elles tournent sur les cœurs des threads monde et workers, pas sur le thread principal.

Crema les reconnaît après chargement et patch du jeu grâce à une empreinte (FNV-1a 64 sur les mots d'instruction, avec les adresses spécifiques au jeu masquées ; aucun code du jeu dans les sources), puis place un appel HLE sur leur première instruction. Règles pour préserver l'exactitude :
- le code natif ne modifie que ce que la routine PowerPC modifie également ;
- les cas non pris en charge (diviseur nul, table de hachage non construite) sont renvoyés au code invité : il exécute la première instruction de la routine puis reprend à la seconde ;
- l'appel HLE voit l'adresse propre de la routine dans le pointeur d'instruction (interpréteur et JIT), un seul handler sert donc toutes les copies.

Test PC (`Crema tests/nativetest`) : routine du jeu dans l'interpréteur comparée au chemin HLE, 4 millions de cas par routine, plus l'appelant réel du jeu pour le hash : résultats identiques. Ninja Gaiden 3 lie la même routine de division ; l'empreinte l'y a aussi détectée.

## 📈 Coût du profilage (mesuré)

Chronométrer chaque appel OS (deux `rdtsc` autour de chacun, environ 300 000 appels/s) coûtait environ 11 % du cœur principal de BotW ; les sessions profilées étaient donc plus lentes que le jeu normal. Désormais, les 64 premiers appels d'une fonction dans une fenêtre de rapport sont chronométrés, puis un appel sur 16, compté comme 16 (Crema Lab v03.35). Les adresses du profil v03.34 le montraient : 11 % du cœur 1 dans les blocs de 16 octets autour des deux `rdtsc`.

## 🧪 Méthodes de découverte

- Échantillonneur du kit, par thread, avec conservation de l'ELF release de chaque build : `llvm-symbolizer-21` nomme les fonctions. Les builds release n'ont pas d'informations de lignes ; les points chauds internes sont localisés avec les adresses d'échantillons et `llvm-objdump-21 -d`.
- Les noms C++ manglés sont associés à leur adresse et taille avec `llvm-nm -C`.
- Des timers par étape dans le chemin draw (TSC autour de chaque étape, affiché toutes les 5 s) donnent la répartition par draw, que l'échantillonneur ne peut pas fournir à cause de l'inlining.
- Les logs de temps envoyés au PC (Crema Lab Link) fournissent FPS, pourcentage d'inactivité du thread de rendu et coûts par étape à chaque essai, sans récupérer de fichiers de log.
- Les échantillons JIT portent la fonction invitée et son offset x86. Le recompileur construit pour PC (`Crema tests/jittest`) compile la même fonction du jeu et produit son x86 ; un offset chaud peut donc être lu comme une instruction. Il fournit aussi le nombre d'octets de code par type d'instruction intermédiaire sur le jeu entier, ce qui indique où une modification de génération de code peut être rentable.
