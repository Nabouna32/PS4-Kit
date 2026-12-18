# Notes de fusion — journal de crash, échantillonneur, profileur burst et outils hôtes

> Version : 1.0 | Dernière mise à jour : 2026-12-18 13:44 (Europe/Paris)

Fusion du 2026-10-25 à partir des fichiers `port/ps4_crashlog.cpp` et `port/ps4_sampler.cpp` des 12 portages, de `port/ps4_profile.cpp` de SSBU et des scripts hôtes (`crashlog.sh`, `profile.sh`, `profile.py`, `hotfuncs.py`, `decode-flight.py`, `klog-capture.py` de PS2). Les portages sources n'ont pas été modifiés.

## 📂 Fichiers du kit

| Fichier | Rôle |
|---|---|
| `runtime/ps4_kit_diag.h` | API publique, macros de configuration à l'édition de liens, prototypes des hooks ; section interne `PS4_KIT_DIAG_INTERNAL` avec les tests d'adresses de code sûrs en contexte signal partagé par les trois fichiers C++. |
| `runtime/ps4_crashlog.cpp` | Dossier de données (avec renommage unique), trace de démarrage, gestionnaire de crash, piles de signaux, rapport `std::terminate`, suivi des fichiers ouverts. |
| `runtime/ps4_sampler.cpp` | Échantillonneur SIGPROF à 1 kHz, surveillance et dumps des threads, rapport d'occupation CPU, compteurs d'attente, profileur de points chauds. |
| `runtime/ps4_profile.cpp` | Profileur burst conservé (voir plus bas). |
| `scripts/diag-env.sh`, `diag.conf.example` | Paramètres des outils : fichier de configuration, environnement et ligne de commande. |
| `scripts/crashlog.sh` | Récupération et symbolisation des traces de démarrage, crashs, dumps de blocage, logs applicatifs et fichiers de faute GPU. |
| `scripts/profile.sh`, `profile.py` | Récupération et nommage de `samples.log`, `profile.log`, `profiles/profile_N.txt`. |
| `scripts/hotfuncs.py` | Code invité et x86 des fonctions traduites les plus occupées (toute ISA invitée connue de llvm-mc). |
| `scripts/decode-flight.py` | Décodage des flux de commandes du flight recorder RADV (inchangé, hormis l'en-tête). |
| `scripts/klog-capture.py` | Capture klog GoldHEN jusqu'au core dump du titre. |

## 🧪 Vérification de compilation

Sous WSL, l'ordre des options est important : `$PS4_CXX_FLAGS` doit précéder `$PS4_BASE_FLAGS` (en-têtes libc++ avant les en-têtes C). L'ordre inverse échoue avec « `<cstring>` tried including `<string.h>` but didn't find libc++'s `<string.h>` », y compris sur les propres fichiers des portages (vérifié avec `ps4_crashlog.cpp` de Vita3K).

```bash
wsl -e bash -lc 'source ~/vita3k/toolchain/env.sh; cd "/mnt/e/PS4 Projects/ps4-kit/runtime"; \
  clang++-21 $PS4_CXX_FLAGS $PS4_BASE_FLAGS -isystem $PS4_SYSROOT/include -march=btver2 -std=c++20 -O2 -Wall -Wextra -c ps4_crashlog.cpp -o /tmp/c.o'
```

Les trois fichiers C++ compilent sans avertissement avec `-Wall -Wextra` ; l'en-tête compile en C11 et C++20. Un test de liaison (`ld.lld -pie -T openorbis/link.x`) a confirmé que les hooks/configurations absents sont résolus localement à 0 (weak caché), ne créent aucun import dynamique et que les définitions du portage prennent le dessus.

## 🔗 Wrappers du linker

Définis (tous deux **weak**, afin que les wrappers de la couche fichiers soient prioritaires) :
- `__wrap_open(const char*, int, ...)` appelle `__real_open`, puis `ps4_diag_note_open`.
- `__wrap_close(int)` appelle `ps4_diag_note_close`, puis `__real_close`.

Références (weak cachées ; nulles sans le `--wrap` correspondant, puis la fonction simple est utilisée) : `__real_open`, `__real_close`, `__real_pthread_create`.

Les journaux de crash de chaque portage définissaient des `__wrap_open/__wrap_close` forts qui effectuaient aussi le travail de la couche fichiers (chemins netfs `/net` : Crema, Sonic, SSBU, M33… ; `ps4_fileat_opened/closed` : HENkaku, Conker ; résolution des chemins relatifs : Conker). Ce travail appartient à la couche fichiers et n'a pas été repris ici. **Si la couche fichiers du kit définit des wrappers forts, elle doit appeler `ps4_diag_note_open(fd, path)` après chaque ouverture réussie et `ps4_diag_note_close(fd)` avant la fermeture réelle**, sinon les rapports de fuite de descripteurs restent vides. Sans wrappers forts, les wrappers faibles du diagnostic assurent le suivi, mais les chemins relatifs et `/net` ne bénéficient d'aucun traitement spécial.

## 🧵 Appels nécessaires au démarrage d'un thread

Le trampoline de thread `ps4_runtime.cpp` des portages (`__wrap_pthread_create`) appelle dans chaque nouveau thread :
`ps4_install_signal_stack()`, `ps4_watch_thread("(unnamed)")` et, pour SSBU, `ps4_profile_thread_begin()`. Le kit conserve ces noms et signatures. Le thread principal reçoit sa pile de signal dans le constructeur du journal de crash (priorité 101) et son slot de profileur burst dans un constructeur (priorité 102) : l'appel dans `main()` de SSBU n'est plus nécessaire. `ps4_watch_thread` appelle le `ps4_heap_private_arena(name)` du runtime s'il existe (weak).

## 🧩 Fonctionnalités et provenance

### `ps4_crashlog.cpp`

| Fonction | Provenance | Notes |
|---|---|---|
| Trace de démarrage dans un constructeur priorité 101 ; gestionnaire ILL/ABRT/FPE/BUS/SEGV, registres, adresses de code sur la pile, `ps4_trace_callers` | Tous, lignée DolphinPS4 | |
| Crash imbriqué dans le gestionnaire → `_exit` (ne pas retourner : la lecture fautive se répétait indéfiniment) | Tous sauf G-Diffuser | G-Diffuser retournait encore à l'action par défaut |
| Faute juste sous RSP → ligne « ran out of stack » | Tous sauf G-Diffuser | |
| Thread timer (15 s), `ps4_dump_thread_stacks` et `ps4_crash_guest_info` après la partie sans verrou ; `_exit` au lieu du core dump système (blocage FW 13.52) | Tous sauf G-Diffuser | Thread timer créé via `__real_pthread_create` (le tas peut être verrouillé) |
| Ligne « fatal signal » précoce avant toute opération susceptible de fauter (buffer statique, écriture seule) | Crema, DawnStation | Inclut maintenant l'ID du thread |
| Si `crash.log` ne peut pas être ouvert, rapport dans la trace de démarrage | rpcs3 (Crema 1.69/1.73) | |
| Vérification de lisibilité par écriture dans un pipe (`EFAULT`) pour le scan de pile | HENkaku, Conker, SMW, SSBU, M33, Resonance, Sonic, xemu | Absente de rpcs3/Crema/PS2 |
| Pile de signal par thread, libérée par destructeur de clé pthread ; page de garde ; log de profondeur maximale | rpcs3 (v01.25, v01.56/57) | Taille configurable (128 Kio par défaut, 512 Kio pour rpcs3). Remise à zéro et mesure de profondeur uniquement avec `ps4_diag_set_signal_stack_stats(1)` (un memset complet par thread). |
| Hooks `ps4_crash_guest_regs`, `ps4_crash_jit_info`, `ps4_crash_note`, `ps4_crash_restart`, `ps4_crash_guest_info` | rpcs3, Crema, PS2 (+ guest_info partout) | Passés en hidden-weak (forme PS2) pour qu'un hook absent ne devienne jamais un import dynamique. |
| Gestionnaire `std::terminate` avec `what()` | Tous | `what()` protégé par `__cpp_exceptions` (Dolphin compile avec `-fno-exceptions` : type seulement). rpcs3 écrivait le message deux fois dans la trace ; le kit une seule. |
| Dossier de données déterminé à la première utilisation sans tas ; `ps4_data_dir()`, `ps4_crash_log_path()`, `ps4_data_dir_moved()` | HENkaku, Conker | Noms kit `ps4_diag_*` ; anciens noms conservés en définitions weak. |
| Renommage unique d'un ancien dossier et réécriture de chemins dans les fichiers listés | rpcs3, Crema (réécriture), HENkaku (renommage + repli), Resonance (renommage) | Généralisé avec `PS4_DIAG_OLD_DATA_DIR` et `PS4_DIAG_MIGRATE_FILES`. Réécriture en flux via buffer de pile de 8 Kio vers `<file>.moving`, puis rename (ancien buffer statique de 1 Mio et troncature en place). |
| Conservation de la trace de l'exécution précédente | HENkaku (`boot-trace.prev.log`), rpcs3 (`-prev`/`-game`), Crema/PS2 (`-game`/`-launcher`) | Généralisation : `boot-trace-game.log` si l'ancienne trace contient `PS4_DIAG_GAME_MARKER` ou si `PS4_DIAG_GAME_STOP_FILE` existe ; sinon `boot-trace-prev.log`. |
| Suivi des fichiers ouverts et `ps4_open_calls_report` | rpcs3, Crema (1.75) | API `ps4_diag_note_open/close` pour la couche fichiers ; 1 024 descripteurs suivis (contre 4 096 : 540 Kio de BSS pour des numéros que la PS4 ne fournit jamais). Scan des appelants vérifié et borné (400 mots au-dessus du frame pouvaient dépasser la pile d'un nouveau thread). |

Nouveautés du kit, absentes des portages :
- **Plage de texte issue du script linker** (`__text_start` à `__eh_frame_start`) au lieu d'une fenêtre supposée (64 Mio, 128 Mio pour rpcs3, 1 Gio pour SSBU/SMW). Le `profile.cpp` de SSBU utilisait déjà `__eh_frame_start` après qu'une fenêtre de 1 Gio avait lu une adresse non mappée (v00.12). La plage inclut .rodata (mappée et lisible ; d'où le point suivant).
- **Adresses de retour uniquement** dans tous les scans de pile (rapport de crash, dumps de threads, chaînes d'attente, suivi des ouvertures, `trace_callers`) : une valeur n'est retenue que si une instruction `call` se termine juste avant elle (`E8 rel32` et toutes les formes `FF /2`, longueur décodée avec ModRM/SIB). Origine : `profile.cpp` SSBU (v00.13), étendue à tous les encodages `call r/m`. Les anciennes listes contenaient de nombreuses valeurs périmées et des pointeurs .rodata (un test rpcs3 avait affiché `GCC_except_table9` comme frame). Risque : une forme d'appel non reconnue serait omise ; tous les appels near x86-64 sont couverts.
- **Deux threads qui crashent simultanément :** le second attend jusqu'à 20 s le rapport du premier au lieu de faire `_exit` via le compteur de profondeur partagé, ce qui tronquait le premier rapport. Une faute dans le thread de rapport lui-même provoque toujours une sortie immédiate.
- **Interrupteurs à l'exécution :** journal de crash (actif par défaut ; désactivé = aucun fichier, l'application se termine quand même), trace de démarrage (active), suivi des fichiers ouverts (actif). Les dumps de threads (actifs) sont dans le fichier sampler.
- Ouverture de la trace de démarrage thread-safe (état atomique ; récursion depuis le même thread renvoie -1) : les portages pouvaient ouvrir deux fois le fichier lors de deux premiers loggers concurrents.
- `ps4_boot_tracef`, variante printf.

### `ps4_sampler.cpp`

| Fonction | Provenance | Notes |
|---|---|---|
| Échantillonneur SIGPROF à 1 kHz, fenêtres de 10 s, chaque bucket vu deux fois (jusqu'à 1 500), liste des modules | Tous | 16 threads (contre 4–12) ; noms copiés (rpcs3 conservait le pointeur de l'appelant). |
| Interrupteur pause/reprise `ps4_sampler_set_enabled` | rpcs3, Crema, PS2… (12 portages) | |
| Chaînes d'attente pour les échantillons dans les bibliothèques système, limites de pile via `pthread_attr_get_np` | rpcs3 (v01.37, v01.51) | Chaîne désormais vérifiée par adresses de retour. Remplace la lecture « mot à RSP » et le parcours frame-pointer de M33 (omis avec -O2 et non borné jusqu'à RSP + 1 Mio). |
| Réinscription par nom qui reprend le slot | M33, Resonance, SMW, SSBU, Conker, Sonic, xemu, HENkaku | |
| Points d'entrée libkernel (`symbol`) pour nommer les échantillons système | Crema | Utilisés maintenant par `profile.py` (pas par l'ancien script Crema). |
| Hook propriétaire JIT (`ps4_jit_owner`) et `hotfuncs.bin` (`ps4_jit_dump_function`) | Crema, PS2 | Sortie `jit 0x.. guest XXXXXXXX +off` (anciennement `ppc`) ; scripts compatibles avec les deux formes. |
| `jitcode.bin` / `mem1.bin` toutes les 60 s | Tous (Dolphin) | Écriture uniquement si code JIT ou RAM invitée présente ; interrupteur `ps4_sampler_set_code_dumps`, `ps4_sampler_set_guest_ram` et anciens globals conservés. |
| Surveillance et dumps de threads, décodage `_umtx_op`, vérification de pile valide | Tous ; réutilisation de slots et générations rpcs3 | 128 slots (96 + réutilisation pour rpcs3) ; marqueur « in a system call » sur la ligne RIP ; le thread de dump s'exclut lui-même. |
| Hooks `ps4_recompiler_status`, `ps4_hang_guest_threads`, `ps4_crash_jit_info` dans les dumps | rpcs3, Crema, PS2 | hidden-weak. |
| Rapport d'occupation CPU, `ps4_thread_cpu_tick`, requête SIGUSR2 pour les threads sans tick | rpcs3 | Le tick retrouve son slot si celui-ci a changé de propriétaire (contrôle de génération). |
| `ps4_wait_add/total` | Tous | 16 slots définis par l'application (contre 6 avec significations Dolphin). |
| Profileur de points chauds (`ps4_hot_profiler_set_enabled`) | Conker (v00.13) | Détection des appels système redémarrés depuis SSBU ; générations de slots ; partage du signal de dump avec les dumps de threads via un verrou borné (ils modifiaient les mêmes champs par thread). |
| Déclarations asm-label `ps4k_` des fonctions sce | Sonic | Les prototypes des en-têtes toolchain entraient en conflit avec le build SRB2. |

**Surcoût :** aucune allocation tant qu'un profileur n'est pas activé. Les buffers sampler par thread (384 Kio chacun), le scratch de rapport (~700 Kio) et le profileur de points chauds (2 Mio) sont alloués avec calloc à la première utilisation. Les portages les plaçaient en BSS statique (environ 7 Mio dans rpcs3, avec le buffer de migration de 1 Mio et la table de fichiers ouverts, que le profilage soit actif ou non). Tous les handlers de signal s'exécutent sur la pile de signal du thread (`SA_ONSTACK`) et conservent `SA_RESTART`.

### `ps4_profile.cpp` (conservé)

Conservé car il apporte ce que le sampler ne fait pas : tous les threads de l'application (index de slot TLS, sans recherche dans le handler), quelques secondes à 250 Hz à la demande (SSBU en démarre un lorsque le framerate baisse), échantillons système nommés par module avec octets de code autour du point le plus occupé, et détection des appelants la plus propre.

Modifications :
- Signal **SIGVTALRM (26)** au lieu de SIGPROF : le sampler et le profileur burst de SSBU installaient tous deux un handler SIGPROF ; le dernier remplaçait silencieusement le premier.
- Filtre de threads par préfixe de nom via `ps4_profile_set_threads` (liste SSBU auparavant codée en dur : `guest, gpu, vsync, shader compiler, status, window, dxvk-cs, dxvk-shader, dxvk-descriptor` ; SSBU doit la fournir lors de la migration). Sans filtre : tous les threads inscrits, avec le risque décrit plus bas.
- Noms de threads via le hook `ps4_profile_thread_description(tid)` (ancien `rt_thread_description` de SSBU), sinon `scePthreadGetname`.
- Désactivé par défaut (`ps4_profile_set_enabled`) ; `ps4_profile_start` renvoie false lorsqu'il est désactivé.
- Anneaux d'échantillons alloués à la première utilisation pour chaque slot échantillonné (SSBU : 10 Mio statiques) ; aucun `new` à chaque exécution ; dossier via `ps4_diag_data_dir()` ; ligne de fin dans la trace de démarrage plutôt que stderr.

## 🚫 Éléments laissés de côté (spécifiques aux applications)

- Travail de la couche fichiers dans `__wrap_open/__wrap_close` (netfs, fileat, chemins relatifs) : voir « Wrappers du linker ».
- Dossiers codés en dur (`/data/rpcs3`, `/data/Crema`, `/data/dawn`, `/data/HENkaku`, `/data/SSBU`, `/data/srb2`, `/data/xemu`, `/data/gdiffuser`, etc.) remplacés par `PS4_DIAG_DATA_DIR`. Valeur par défaut : `/data/ps4-kit` (ou `-DPS4_KIT_DATA_DIR=` à la construction du kit).
- Listes de fichiers de migration propres à chaque application (rpcs3 : `games.yml, config.yml, launch.txt, vfs.yml` ; Crema : `launcher.ini, launch.txt, played.ini, settings.xml`) remplacées par `PS4_DIAG_MIGRATE_FILES`.
- Marqueur `"] game: "` de rpcs3 et `last-stop.txt` remplacés par `PS4_DIAG_GAME_MARKER` / `PS4_DIAG_GAME_STOP_FILE`.
- Commentaires sur les noms de threads émulateur, significations des slots d'attente Dolphin, décodage invité Crema/rpcs3/SMW : conservés sous forme de hooks. Appel `guest-code.py` de rpcs3 dans `crashlog.sh` remplacé par `PS4_CRASH_HOOK` ; en-têtes de section invité (`== PSP CPU at the crash`, `== SH4 at the crash`, `== guest CPU at the crash`, section `Active PPC instance` de `log.txt` Crema) par `PS4_GUEST_SECTION` ; recherche des erreurs de RPCS3.log par `PS4_APP_LOG_ERRORS`.
- Chemins fixes `~/ssbu-build` et recherche NRO de `profile.py` SSBU remplacés par `--elf`, `--ro-log`, `--ro-dir` ou un fichier générique `--regions`.
- Anciennes copies G-Diffuser : aucune fonctionnalité absente des autres.

## ⚙️ Paramètres des portages lors d'une migration

| Portage | Paramètres |
|---|---|
| Crema | `PS4_DIAG_DATA_DIR("/data/Crema")`, ancien dossier `/data/CemuPS4`, fichiers `launcher.ini, launch.txt, played.ini, settings.xml`, marqueur `"] game: "`, fichier d'arrêt `last-stop.txt`. |
| rpcs3 | `/data/rpcs3`, ancien `/data/rcps3`, fichiers `games.yml, config.yml, launch.txt, vfs.yml`, même marqueur/fichier d'arrêt, `ps4_diag_set_signal_stack_size(512*1024)` avant création des threads (gestionnaire access violation). |
| HENkaku | `/data/HENkaku`, ancien `/data/Vita3K` (pas de réécriture de fichiers). |
| Resonance | `/data/Resonance`, ancien `/data/DeCast-S4`. |
| SSBU | `/data/SSBU` ; `ps4_profile_set_threads` avec ses neuf préfixes ; `ps4_profile_set_enabled(1)` à l'endroit où il démarre les profils. |
| Autres | Leur dossier `/data/<nom>` (Conker, March33, SMW, srb2, xemu, dawn, gdiffuser). |

## 🔄 Changements de sortie visibles par les outils des portages

- Trace précédente : `boot-trace-prev.log` (HENkaku/Conker écrivaient `boot-trace.prev.log`, Crema/PS2 `boot-trace-launcher.log`).
- Les listes de pile ne contiennent que des adresses de retour ; l'en-tête de crash nomme l'ID du thread.
- `jit ... guest XXXXXXXX +off` (anciennement `ppc`) ; l'en-tête du profil de points chauds ne mentionne plus « Conker ».
- `open() files still open: N in M groups` (suppression de « (not file streams) »).
- Les profils burst ont une ligne d'en-tête `threads sampled:`.

## ⚠️ Pièges à garder en tête

- Des threads « bloqués » dans `mspace_malloc` dans un profil attendaient activement le verrou spin de dlmalloc (livelock `USE_SPIN_LOCKS`) ; le correctif était l'utilisation de verrous bloquants dans le tas, pas dans le profileur. Les signaux aggravent le problème car chaque interruption prolonge la durée du verrou.
- `libkernel 0x800003710` en tête d'un profil signifie un appel système redémarré (stub `_umtx_op` à +0x371a, thread replacé dans son syscall par `SA_RESTART`) : c'est une attente, pas du travail. Le kit marque « after syscall » et « on syscall » comme attente.
- Le sampler à 1 kHz gelait SMW après environ 40 s (thread en attente GPU dans un wait libkernel interrompu) : n'enregistrer que les threads CPU-bound ; préférer le profileur de points chauds ou burst avec filtre de threads.
- `pthread_getcpuclockid` échoue sur PS4 : les threads occupés incrémentent leur propre horloge ; les autres sont interrogés par SIGUSR2.

## 🚦 Signaux utilisés

Gestionnaire de crash : SIGILL/ABRT/FPE/BUS/SEGV ; sampler : SIGPROF (27) ; profileur burst : SIGVTALRM (26) ; dumps de threads et profileur de points chauds : SIGUSR1 (30) ; interrogation d'occupation CPU : SIGUSR2 (31). Tous utilisent `SA_SIGINFO | SA_RESTART | SA_ONSTACK` (crash : `SA_SIGINFO | SA_ONSTACK`).

## 🖥️ Outils hôtes

Les paramètres sont lus par priorité croissante : fichier `kit.conf` (`-c`, `$KIT_CONF`, `./kit.conf` ou `scripts/../kit.conf`), environnement, puis options. Clés : voir `scripts/diag.conf.example` (`PS4_HOST`, `PS4_FTP_PORT`, `PS4_DATA_DIR`, `PS4_TITLE_ID`, `PS4_APP_NAME`, `PS4_BUILD_ROOT`, `PS4_ELF_DIR`, `PS4_LOGS_DIR`, `PS4_ELF`, `PS4_APP_LOGS`, `PS4_APP_LOG_ERRORS`, `PS4_GUEST_SECTION`, `PS4_CRASH_HOOK`, `PS4_GAME_STOP_PATTERN`, `PS4_SCREENSHOTS`, `PS4_SCREENSHOTS_DOWNLOAD`, `PS4_GPU_DIR`, `PS4_JIT_MAP`, `PS4_SYMBOLIZER`). Aucune adresse de console n'est codée en dur : une récupération sans adresse s'arrête avec un message.

```bash
crashlog.sh -H 192.168.0.212 -d /data/HENkaku            # récupérer et symboliser (ELF selon la version de la trace)
crashlog.sh -c ~/cemups4/kit.conf -n                     # relire les données récupérées précédemment
profile.sh -c kit.conf -b -- --top 40 --window 60-120    # sampler + profils points chauds et burst
python3 profile.py --elf v01.23.elf samples.log profile_3.txt
python3 hotfuncs.py hotfuncs.bin samples.log --triple powerpc --thread core=2
python -I klog-capture.py --host 192.168.0.212 --title DAWN00001 klog.txt   # ou ancienne forme positionnelle
python -I decode-flight.py logs/gpu/ib-2.bin 1234
```

Tests hors ligne sur les logs des portages : `crashlog.sh -n` sur un crash.log rpcs3 et un hang.log Crema ; `profile.py` sur les `samples.log` rpcs3 et Crema et un profil burst SSBU (avec `--ro-log`) ; `hotfuncs.py` sur un `hotfuncs.bin` Crema. Aucun test sur console (aucune récupération exécutée).

Correctifs de scripts repris au passage : la symbolisation ajoute l'adresse ELF de `__text_start` (déjà fait par `profile.py` SSBU ; vaut 0 avec `link.x` OpenOrbis, donc sans effet aujourd'hui) ; le `crashlog.sh` de Conker était une copie de celui de HENkaku et récupérait `/data/HENkaku` — les paramètres rendent cette erreur impossible.

## ❓ Questions ouvertes

1. **Propriété de `__wrap_open/__wrap_close`.** La couche fichiers du kit définit-elle des wrappers forts ? Si oui, elle doit appeler `ps4_diag_note_open/close`. Si deux helpers définissent chacun des versions weak, le linker conserve l'objet rencontré en premier.
2. **`ps4_data_dir()` :** défini weak ici pour les appelants HENkaku/Conker. Si le runtime définit une version forte avec un autre dossier, les fichiers de crash continuent d'utiliser `ps4_diag_data_dir()`.
3. **Pile de signal par défaut de 128 Kio :** entre les 64 Kio des portages et les 512 Kio de rpcs3. Les applications dont les handlers `SA_ONSTACK` font un vrai travail doivent augmenter cette taille ; vérifier avec `ps4_diag_set_signal_stack_stats(1)`.
4. **Profileur burst sur « tous les threads » par défaut :** sûr uniquement pour les profils courts ; les attentes GPU de type SMW peuvent geler. Le kit doit-il se limiter aux threads enregistrés/surveillés ou exiger un filtre ?
5. **Vérification des appels sur matériel :** lit jusqu'à 7 octets avant les valeurs candidates dans l'image eboot (text + rodata, mappés). SSBU faisait de même sur matériel ; le décodage FF /2 élargi n'y est pas testé.
6. SIGVTALRM pour le profileur burst n'a pas été testé sur PS4 (aucun portage ne l'utilisait).
7. **Journal de crash désactivé :** le handler reste installé et termine lui-même l'application (blocage du core dump FW 13.52). Si « désactivé » devait signifier « rapport de crash système », il faudrait utiliser SIG_DFL à la place — non recommandé.
