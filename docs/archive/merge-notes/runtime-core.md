# Notes de fusion — cœur du runtime

> Version : 1.0 | Dernière mise à jour : 2026-12-18 13:44 (Europe/Paris)

Fichiers concernés : \`ps4_runtime.cpp\`, \`ps4_dlmalloc.c\`, \`ps4_crt1.S\`, \`ps4_string.c\`, \`ps4_random.c\`. Fusion réalisée le 2026-10-25 à partir des copies \`port/\` des 12 portages. API publique : \`runtime/ps4_kit.h\`.

## 📚 État des copies d'origine

\`ps4_runtime.cpp\` (comparaison après retrait des CR et normalisation du tag de log et des noms de mapping propres à chaque application) :

| Portage | Lignes | Relation |
|---|---:|---|
| Sonic (10-10) | 780 | Base ; seule différence avec Resonance : déclarations asm-alias \`ps4k_\` (en-têtes PacBrew). |
| Resonance (10-12) | 780 | Base. |
| March33 | 787 | Base + \`ps4_heap_footprint\`. |
| SMW | 796 | + plafond pool système 256 Mio, \`ps4_new_thread_cores\`, piles 4 Mio, \`ps4_boost_thread\`. |
| SSBU | 798 | SMW + appel \`ps4_profile_thread_begin()\` (fort, non weak). |
| Vita3K | 797 | + plafond 256 Mio, \`ps4_heap_footprint\`, \`ps4_boost_thread\`. |
| Conker | 796 | Vita3K + cœurs 0x7F, \`ps4_thread_entry\` (sans boost). |
| xemu-ps4 | 801 | + noms d'arènes xemu, PROT_NONE = réservation, limitation des logs mmap, \`ps4_boost_thread\`. |
| G-Diffuser-PS4 | 879 | + adresse fixe du tas, sonde mémoire exécutable (5 méthodes, sigsetjmp), sonde alias JIT ; wrapper pthread_create retiré. |
| PS2 (10-21) | 1 122 | Ancien instantané de CEMUPS4 : aucun élément absent de CEMUPS4. |
| CEMUPS4 (10-23) | 1 161 | + logStack borné, attente overflow, 20 arènes de 10 Mio, compteurs d'opérations par thread, sonde mémoire exécutable (3 sources, correction RIP/RSP), cœurs 0x7F, sonde TSC, boost, rapport tas, benchmark timer. |
| rcps3 | 1 562 | Sonde exécutable CEMUPS4 + tas principal en mémoire directe, 6 tas overflow libérables, comptabilité d'usage, profileur échantillonné du tas, grandes arènes compilateur, garde de l'image programme (5 wrappers supplémentaires), noms d'arènes RPCS3. |

Les ajouts des variantes les plus longues sont donc surtout génériques. Les éléments propres aux applications sont les listes de noms de threads et l'ordre des tas RPCS3 ; ils sont désormais des paramètres (voir plus bas).

\`ps4_dlmalloc.c\` : quatre variantes. Base, puis \`USE_SPIN_LOCKS 0\` (Conker, CEMUPS4, rcps3, PS2), puis \`ps4_heap_top_free\` (CEMUPS4 seulement).

\`ps4_crt1.S\` et \`ps4_string.c\` : identiques dans les 12 portages, copiés octet pour octet (CRLF conservés).

\`ps4_random.c\` : identique dans 11 portages. Sonic déclarait \`sysctl\` manuellement, car l'OpenOrbis de PacBrew n'a pas \`<sys/sysctl.h>\`, tandis que les autres l'incluent. La version du kit utilise \`__has_include\` et fonctionne dans les deux cas.

## 🧩 Fonctionnalités et provenance

| Fonctionnalité | Origine | Forme dans le kit |
|---|---|---|
| Tas dlmalloc mspace, page de garde, éloignement de 0x200000000, autotest | Tous | Repris tel quel. |
| \`USE_SPIN_LOCKS 0\` (verrous dlmalloc bloquants) | Conker, CEMUPS4, rcps3, PS2 | Inclus, commentaire fusionné (Crema 1.61, Conker v00.09/10, TOTK). |
| \`ps4_heap_top_free\` | CEMUPS4 | Inclus, utilisé par \`ps4rt_heap_report\`. |
| Assert statique : \`pthread_mutexattr_t\` ≥ 8 octets | Nouveau | \`dlmalloc\` conserve l'attribut sur la pile dans \`pthread_init_lock\` lorsque les spin locks sont désactivés. Avec le type musl de 4 octets, il écraserait 4 octets de pile à chaque nouveau mspace ; le build échoue donc plutôt que de produire cette corruption. |
| Tas principal ≤ 256 Mio dans le pool système | SMW, Vita3K, Conker, SSBU | \`system_pool_max\` par défaut (512 dans Sonic/Resonance/March33/xemu/G-Diffuser/CEMUPS4/PS2). |
| Tas principal en mémoire directe en premier | rcps3 | \`source_order = PS4_KIT_HEAP_DIRECT_FIRST\`. |
| Adresse de base fixe du tas | G-Diffuser | \`fixed_address\` (tas principal seulement, pools flexibles seulement ; G-Diffuser le plaçait dans \`reserveAwayFromKernel\`, donc chaque mmap l'essayait en premier). |
| Tas direct de dernier recours éloigné du noyau | rcps3 (\`createDirectHeapAway\`) | Utilisé pour chaque tas direct (le \`createDirectHeap\` Sonic laissait le placement au noyau). |
| Plusieurs tas overflow, libérés lorsqu'ils sont vides, réserve directe | rcps3 | Inclus. \`max_overflow_heaps\` (6) et \`overflow_direct_reserve\` (192 Mio) sont configurables. |
| Attente des threads pendant la création d'un tas overflow | CEMUPS4 | Couvert par le verrou rcps3 et la nouvelle tentative « un autre thread en a ajouté un » ; le verrou dort désormais au lieu d'appeler \`sched_yield\`. |
| Arènes par thread, réutilisation des arènes des threads terminés | Tous | Inclus. Les listes de noms sont des paramètres applicatifs ; valeurs par défaut : 20 arènes de 10 Mio (CEMUPS4/rcps3). |
| Grandes arènes compilateur (10 × 32 Mio) | rcps3 | \`ps4_kit_set_big_arena_threads\`. |
| Compteurs d'opérations par thread dans \`checkHeap\` | CEMUPS4 | Inclus. |
| Comptabilité de mémoire utilisée (\`ps4_heap_in_use_mib\`) | rcps3 | Incluse, toujours active (deltas thread-local). |
| Profileur échantillonné du tas | rcps3 | Inclus, **désactivé par défaut** (\`ps4_kit_set_heap_profiler\`) ; tables (~3,5 Mio) mappées à la première utilisation au lieu d'occuper .bss. |
| Scans de pile bornés | CEMUPS4 (\`QueryMemoryProtection\`), rcps3 (pile pthread) | Fusion : fin de pile pthread, sinon fin du mapping, sinon fin de page. |
| Plage de code pour les scans de pile | Nouveau | \`__text_start\` à \`__eh_frame_start\` (weak), au lieu d'une fenêtre fixe de 16 Mio (logStack) ou 128 Mio (profileur). |
| Sonde de mémoire exécutable | CEMUPS4/rcps3 (pool système, ordinaire, direct) + G-Diffuser (mmap+mprotect, flexible nommé, JIT shm, log alias) | Une sonde, six sources dans cet ordre. \`sigaction\` FreeBSD est déclaré avec sa propre structure, sans dépendre de l'en-tête signal utilisé par le build. G-Diffuser utilisait le \`SIGBUS\` musl (7, qui est \`SIGEMT\` sur FreeBSD). |
| \`ps4_exec_probe()\` | G-Diffuser | Inclus, renvoie l'index de la source. |
| Garde de l'image programme (munmap/mprotect) | rcps3 | Incluse, active par défaut ; **périmètre réduit** : mprotect refusé uniquement sur les segments en lecture seule (code, rodata), munmap sur tout segment. |
| PROT_NONE = réservation uniquement | xemu | \`ps4_kit_set_mmap_reserve_prot_none\`, désactivé par défaut (une application qui applique mprotect à cette plage a besoin qu'elle soit adossée à de la mémoire). |
| Limitation des logs mmap (32 premiers, puis un sur 256) | xemu | Incluse pour toutes les lignes de log mmap. |
| \`ps4_heap_footprint\` (principal + overflow) | March33, SMW, SSBU, Vita3K, Conker | Inclus. |
| \`ps4rt_heap_footprint\`, \`ps4rt_heap_report\` | CEMUPS4 | Inclus ; le rapport couvre maintenant chaque tas overflow. |
| \`ps4_new_thread_cores\` | SMW, SSBU | Inclus ; par défaut, cœurs du processus lus à la première allocation (0x7F avec le 7e cœur, sinon 0x3F). Conker/CEMUPS4/rcps3 imposaient 0x7F ; les autres 0x3F. |
| Pile minimale de thread | Tous (2 Mio), SMW/SSBU (4 Mio) | \`ps4_kit_set_min_thread_stack\`, défaut 2 Mio. |
| \`ps4_thread_entry\` (arrêt backtrace, pas de tail call) | Conker | Inclus pour tous les portages. |
| \`ps4_profile_thread_begin\` au démarrage du thread | SSBU | Hook weak. |
| \`ps4_boost_thread\` (priorité 650) | SMW, SSBU, Vita3K, xemu, CEMUPS4, rcps3, PS2 | Inclus, \`ps4_kit_set_boost_priority\`. |
| Horloge \`clock_gettime\` basée sur TSC | Tous | Reprise telle quelle. \`ps4_clock_reads\` n'est compté qu'avec \`ps4_kit_set_count_clock_reads(1)\`. |
| \`ps4_tsc_probe\`, \`ps4_timer_bench\` (tests flottants inclus) | CEMUPS4 | Inclus dans les diagnostics, jamais appelés par le kit. |
| \`pthread_once\` (once sur 4 octets) | Tous | Repris ; les threads en attente temporisent puis dorment. |
| \`__cxa_thread_atexit_impl\` | Tous | Repris tel quel. |
| Hooks de table de remplacement malloc libc (\`ps4_replace_*\`) | Tous | Repris ; statistiques incluant les tas overflow ; usable-size/reallocalign vérifient d'abord la propriété. |
| \`__wrap_malloc_usable_size\` | Nouveau | Optionnel ; celui de musl lirait nos chunks comme les siens. |
| Déclarations kernel asm-alias \`ps4k_\` | Sonic | Utilisées pour chaque appel noyau, afin qu'aucun prototype d'en-tête ne puisse entrer en conflit. |
| Tags de log et noms de mappings | Propres à chaque portage (\`[srb2]\`, \`[cemu]\`, \`"smw heap"\`, etc.) | Paramètre \`log_tag\` (défaut \`ps4\`) : \`[tag] heap: ...\`, \`"tag heap"\`, \`"tag mmap"\`, \`"tag code"\`. |

### 🔧 Correctifs liés au même fait matériel que le gel dlmalloc

Toutes les boucles d'attente \`sched_yield()\` des originaux présentaient le même risque d'inversion de priorité que les spin locks dlmalloc. Cela concernait le verrou de liste libre des arènes, la création de clé d'arène, le verrou des tas overflow, l'attente de dé-pinning, le verrou de site du profileur et les threads en attente de \`pthread_once\`.

Elles utilisent désormais \`Backoff\` : 64 spins \`pause\`, puis \`nanosleep\` de 50 µs (le \`nanosleep\` OpenOrbis appelle \`_nanosleep\` de libkernel). \`sched_yield\` reste uniquement dans le changement de cœur ponctuel de la sonde TSC et dans le benchmark.

Correctifs complémentaires : une réservation placée trop bas par le noyau est désallouée (elle fuyait auparavant) ; l'échec d'un mapping de tas à adresse fixe libère sa plage pour que la taille suivante puisse être essayée ; l'échec de \`create_mspace_with_base\` libère le bloc de l'arène ; les allocations imbriquées pendant la création du tas ne tentent plus de mapper des tas overflow ni de journaliser une erreur dlmalloc pour un mspace nul. Tous les globals utilisés par malloc sont \`constinit\`, et le fichier objet n'a pas d'initialiseur statique.

## 🧊 Course de mise à zéro mémoire paresseuse

Aucun de ces fichiers ne présente ce motif. Les mappings ne sont pas effacés en place : le noyau les met à zéro et aucun autre thread ne peut les voir avant publication. dlmalloc fonctionne avec \`HAVE_MMAP 0\`, donc \`calloc\` efface toujours son propre chunk. Le motif existait dans les gestionnaires de mémoire invitée des portages (SSBU v00.17, TOTK, BOTW), hors du cœur runtime.

## 🧵 Pile de thread fournie par l'appelant (corrigé le 2026-12-03)

\`__wrap_pthread_create\` augmentait la taille de pile dans les attributs du thread (taille par défaut ou \`g_minThreadStack\`) même si l'appelant fournissait sa propre mémoire via \`pthread_attr_setstack\`. Le système place le sommet de pile à l'adresse fournie + taille ; la nouvelle taille dépassait donc le mapping de l'appelant et le thread mourait au premier push (klog : SIGILL « page fault (user write data, page not present) » au sommet de pile).

Le problème a été trouvé dans AndroidPS4 v00.14, où le pool de threads ART mappe ses propres piles d'environ 1 Mio. Le wrapper conserve désormais la taille de la pile fournie par l'appelant ; le tas et les piles paresseuses excluaient déjà ces threads. AndroidPS4 contourne le problème dans ART (\`thread_pool.cc\` : piles d'au moins 2 Mio sous \`__ORBIS__\`) et peut retirer ce contournement.

## 🚫 Éléments laissés de côté

- \`ps4_fault_count\` (Sonic et les autres : « fastmem faults seen by Dolphin's handler ») est propre à Dolphin ; aucun fichier hors \`ps4_runtime.cpp\` ne le référence dans les portages. Un portage qui en a besoin peut définir son propre compteur.
- Les listes de noms d'arènes par application ne sont pas compilées en dur. Aucun thread ne reçoit d'arène si l'application ne le liste pas. Pour retrouver le comportement antérieur, fournir par exemple :
  - **DolphinPS4** (Sonic, Resonance, March33, SMW, SSBU, Vita3K, Conker, G-Diffuser les conservaient sans changement) : \`"CPU thread", "CPU-GPU thread", "Video thread", "VK submission thread", "AsyncShaderCompiler Worker", "DVD thread", "Audio thread - PS4"\`.
  - **Crema (CEMUPS4)** : \`"PPCRecompiler", "OSSched[core=0]", "OSSched[core=1]", "OSSched[core=2]", "LatteThread", "LatteDriver", "compilePl", "vkShaderComp", "plCacheCompiler", "vkDriverPlCache", "fileCache", "PS4AudioOut", "H264Decoder"\` (PS2 : même liste sans \`LatteDriver\`).
  - **xemu** : \`"CPU 0/TCG", "ALL CPUs/TCG", "nv2a.pfifo_thread", "mcpx.apu_thread", "qemu_main"\`.
  - **RPCS3** : liste Crema + \`"PPU[*", "SPU[*", "rsx::*", "RSX*", "cellAudio*", "VK *", "PPU Worker*", "SPU Worker*", "Shader*", "PS4AudioOut*"\` ; grande liste : \`"PPUW.*", "SPRX Worker*", "SPUW.*", "SPU Worker*", "PPU Worker*"\`.
- Le retrait du wrapper \`pthread_create\` de G-Diffuser n'a pas été repris. Son build cessait aussi de passer \`--wrap=pthread_create\`, sans explication dans l'historique d'un seul commit.

## ⚙️ Paramètres par portage pour conserver le comportement lors de la migration

| Portage | Paramètres |
|---|---|
| Sonic, Resonance, March33, xemu, G-Diffuser, CEMUPS4, PS2 | \`system_pool_max = 512 MiB\`. |
| rcps3 | \`source_order = PS4_KIT_HEAP_DIRECT_FIRST\` (\`direct_max\` 1 Gio = valeur par défaut). |
| G-Diffuser | \`fixed_address = 0x1040000000\`. |
| SMW, SSBU | \`ps4_kit_set_min_thread_stack(4 MiB)\` ; ils définissent déjà \`ps4_new_thread_cores\`. |
| Sonic, Resonance, March33, xemu, G-Diffuser | Ancienne valeur : 0x3F pour les nouveaux threads (le défaut kit lit les cœurs du processus). |
| xemu | \`ps4_kit_set_mmap_reserve_prot_none(1)\`. |
| Portages lisant \`ps4_clock_reads\` | \`ps4_kit_set_count_clock_reads(1)\`. |
| rcps3 | \`ps4_kit_set_heap_profiler(1)\` pour activer les lignes de profil. |

## 🔗 Fonctions \`__wrap_\` définies (le build doit transmettre \`--wrap=<fn>\`)

Requises. Elles référencent \`__real_<fn>\` ou sont la raison d'être du runtime :

\`\`\`text
malloc free calloc realloc memalign __memalign mmap munmap mprotect
sceKernelMunmap sceKernelMprotect sceKernelMtypeprotect clock_gettime
pthread_once pthread_create
\`\`\`

Optionnelle (ne définit aucun \`__real_\`) : \`malloc_usable_size\`.

Sans \`--wrap\` pour l'un de \`mmap munmap mprotect sceKernelMunmap sceKernelMprotect sceKernelMtypeprotect clock_gettime pthread_create\`, le lien échoue sur un \`__real_<fn>\` indéfini. Les cinq wrappers de garde de l'image sont nouveaux pour tous les portages sauf rcps3. Non wrappés ici : \`open\`/\`close\` (ps4_crashlog.cpp), wrappers réseau et fichiers (couche E/S).

Autres symboles définis pour le reste du programme : \`__cxa_thread_atexit_impl\`, \`ps4_heap_error\` (appelé par dlmalloc) et entrées de table \`ps4_replace_*\` (référencées par \`ps4_crt1.S\`).

## 🧪 Notes de compilation

- La commande de compilation de la tâche place \`$PS4_BASE_FLAGS\` avant \`$PS4_CXX_FLAGS\`. Les en-têtes C passent alors avant ceux de libc++ et \`<atomic>\` échoue (« \`<cstring>\` tried including \`<string.h>\` »). L'original \`Vita3K/port/ps4_runtime.cpp\` échoue de la même façon (24 erreurs). Avec \`$PS4_CXX_FLAGS\` en premier, \`ps4_runtime.cpp\` compile avec \`-Wall -Wextra\` sans avertissement. Les fichiers C et \`ps4_crt1.S\` compilent comme fournis. \`ps4_random.c\` compile aussi sans libc-overlay. \`ps4_dlmalloc.c\` ne le fait volontairement pas (assertion statique).
- Le C++ nécessite les types pthread de taille FreeBSD fournis par libc-overlay (comme dans les portages).

## ❓ Questions ouvertes

1. **Hooks faibles non définis.** \`ps4_boot_trace\`, \`ps4_install_signal_stack\`, \`ps4_watch_thread\`, \`ps4_profile_thread_begin\`, \`ps4_kit_configure_heap\` et \`__eh_frame_start\` sont des références faibles. Tous les portages liaient crashlog et sampler ; personne n'a testé un lien où un hook manque. Vérifier que create-fself accepte un symbole faible non résolu, ou que lld le résout à 0 sans import dynamique.
2. **Plafond par défaut du pool système à 256 Mio.** Les portages qui utilisaient 512 (Crema, DawnStation, Dolphin) basculeront plus tôt vers les tas overflow. Cela fonctionne, mais coûte une tentative échouée de tas principal par allocation déplacée. 256 est-il le bon défaut du kit ?
3. **Garde d'image active par défaut.** Sûre pour tous les portages connus, mais un portage qui patche ou reprotège son propre segment de code (recompileur auto-modifiant) serait refusé avec une ligne « GUARD: ». Désactivation via \`ps4_kit_set_image_guard(0)\`.
4. **Défaut de \`ps4_new_thread_cores\`.** Il vient de l'affinité du thread principal à la première allocation. Les notes Conker indiquent que le thread principal démarre avec 0x7F. Si un firmware le démarre avec moins de 6 cœurs, le kit revient à 0x3F. Non vérifié sur console sans le 7e cœur.
5. **Ordre de la sonde exécutable.** Le kit essaie d'abord le pool système (ordre CEMUPS4), tandis que G-Diffuser essayait d'abord un mmap ordinaire. Sur les consoles où le pool système exécute du code, le JIT G-Diffuser recevra désormais de la mémoire flexible système plutôt que régulière. Cela correspond à Crema, mais n'a pas été testé avec G-Diffuser.
6. La mémoire directe utilisée pour les blocs exécutables n'est jamais libérée sur munmap (comme CEMUPS4/rcps3). Est-elle remise à zéro ? Aucun appelant ne l'exige, mais personne ne l'a vérifié.
