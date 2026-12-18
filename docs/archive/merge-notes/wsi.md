# Presenter VideoOut Vulkan fusionné

> Version : 1.0 | Dernière mise à jour : 2026-12-18 13:27 (Europe/Paris)

Un seul backend WSI Vulkan pour les portages : `VK_EXT_headless_surface` et `VK_KHR_swapchain` présentés par VideoOut avec RADV lié statiquement. Aucun portage n'utilise encore cette implémentation : aucune migration n'est engagée à ce stade.

La base vient de `SSBU/port/ps4_vk_wsi.cpp`. Les comportements développés dans les branches Vita3K/M33/Conker ont été réimplémentés à partir de leur description, et non copiés. Voir la section [licence et provenance](#licence-et-provenance).

## 🔎 Sources comparées

| Fichier | Lignée | Observations |
|---|---|---|
| `SSBU/port/ps4_vk_wsi.cpp` (698 lignes) | SMW ← Resonance ← Crema | Base retenue : sémaphores timeline conservés, binaires retirés ; trace par étape, pitch, QueueSubmit2. |
| `Conker/ps4/ps4_wsi.cpp` (706) | Vita3K ← M33 ← Resonance ← Crema | Banques et retrait différé, B8G8R8A8, stockage, `ps4_wait_vblank`, `ps4_flip_pending` ; en-tête GPL-2.0+. |
| `vita3k-build/.../vita3k/ps4/ps4_wsi.cpp` (703, 2026-10-23) | version la plus récente de cette branche | Comme Conker, sans B8G8R8A8 ; ajoute « FG forces vsync flips » et réserve les slots 12 à 15 au lanceur. |
| `m33-build/.../ps4/PS4VulkanWSI.cpp` (649, 2026-10-21) | version plus ancienne | Aucun comportement absent des deux versions précédentes ; en-tête PPSSPP GPL-2.0+. |
| `cemups4-build/.../Vulkan/PS4WSI.cpp` (577, 2026-10-17) | Crema, la plus ancienne | Signale encore le sémaphore acquire dans un submit vide (comportement qui a ensuite perdu le périphérique) ; trace des frames. |
| Mesa PS4 Kit, `ac_ps4_drm.c` | winsys | `ac_ps4_submit_flip` ne fait plus que mettre le travail en file sur le thread de soumission et retourne 0 ; un échec de `sceGnmSubmitAndFlipCommandBuffers` est journalisé par le winsys (`radv/ps4: ...`), pas retourné. |

Le « vsync-paced frames » de HENkaku 1.12 correspond au `wait_flipped()` du lanceur (`ps4_launcher.cpp`, buffers propres dans les slots 12 à 15). « FG outputs tracked by VideoOut flip numbers » correspond à `ps4_flip_pending()` et au renderer. Le WSI n'a donc besoin que de `flip_pending()`, `wait_vblank()`, `set_force_vsync()` et de laisser libres les slots 12 à 15.

## 🧩 Fonctionnalités et provenance

| Comportement | Source | Modification |
|---|---|---|
| Surface headless, swapchain sur images linéaires visibles par l'hôte, alignement 2 Mio, pitch issu du layout de sous-ressource | les deux (Crema) | aucune |
| Flip côté GPU via `ac_ps4_submit_flip`, attente CPU et repli `sceVideoOutSubmitFlip` | les deux | `ac_ps4_submit_flip` est une référence **weak** : le lien et le repli fonctionnent avec Mesa sans cette fonction |
| Sémaphores binaires supprimés, timeline conservés (QueueSubmit et QueueSubmit2/KHR) | SSBU | chemin rapide : les submits sans sémaphore passent directement, sans copie de vecteurs ; vraies fonctions de submit résolues une fois à `vkCreateDevice` ; repli `vkQueueSubmit2KHR` pour les périphériques 1.2 ; QueueSubmit2 exposé uniquement si RADV le fournit |
| Fence acquire par submit vide ; sémaphore acquire jamais signalé | les deux | aucune |
| Trois banques de quatre slots VideoOut (0–11), swapchains mises en attente libérées après des flips ultérieurs | idée Conker/Vita3K | réimplémentée ; le contrôle « une swapchain est-elle en attente ? » dans present est atomique (Conker lisait le vecteur sans verrou) |
| Slots 12–15 réservés aux écrans propres à l'application | Vita3K (lanceur) | constante `kAppFirstBuffer` |
| R8G8B8A8 et B8G8R8A8 (VideoOut A8B8G8R8 / A8R8G8B8 = `0x80000000`) | Conker | B8G8R8A8 listé en premier (plume en a besoin ; DXVK choisit le format disponible) |
| Usage storage lorsque les images linéaires le permettent (FSR) | Conker | vérifié par format avant création ; un usage invalide ne produit pas un code d'erreur fiable. Le second essai Conker sans storage est conservé comme repli |
| `vkEnumerateInstanceLayerProperties` (0 couche), couches retirées de `vkCreateInstance` | Conker | ajoute `vkEnumerateDeviceLayerProperties`, retire les couches de création du périphérique ; une énumération d'extensions sous un nom de couche répond `VK_ERROR_LAYER_NOT_PRESENT` (SSBU renvoyait la liste RADV) |
| Trace par étape vers `ps4_boot_trace` (400 premières lignes) | SSBU | référence weak ; `set_step_trace(n)`, 0 désactive |
| Appel anticipé de `video_out_open()`, avec verrou et traces | SSBU | aucune |
| File d'événements flip pour l'attente acquire, polling de 1 ms si elle ne peut pas être créée | SSBU | aucune |
| Attente hors écran : 40 × 5 ms, puis utilisation de l'image malgré tout | les deux | numéros de flip par image plutôt que `n-N+2` (voir ci-dessous) |
| IMMEDIATE devient HSYNC ; FIFO/MAILBOX devient VSYNC | les deux | `set_force_vsync()` (Vita3K forçait VSYNC quand FG était actif) |
| Masquage du splash au premier flip | les deux | aucune |
| Statistiques present dans le log toutes les 10 s | les deux | durée maximale de frame ajoutée ; `present_stats()` pour un overlay ; `set_stats_log()` |
| `flip_pending(grace_us)` | idée Vita3K/Conker | réimplémentée, même polling |
| `wait_vblank(timeout_us)` sur sa propre file vblank, désactivée définitivement après un timeout | idée Vita3K/Conker | le garde-fou 58–61 Hz est déplacé chez l'appelant ; `vblank_rate()` renvoie la fréquence mesurée |
| `flip_info()` | nouveau | champs et compteurs de `sceVideoOutGetFlipStatus`, sans nouveau comportement matériel |
| `vkDestroyDevice` avec swapchains en attente | nouveau | les swapchains en attente de ce périphérique perdent leurs handles Vulkan ; ils ne sont pas libérés plus tard via un périphérique détruit |
| `vkGetPhysicalDeviceSurfaceFormats2KHR`, `...PresentRectanglesKHR`, requêtes present de groupes de périphériques | nouveau | réponses simples ; celles de RADV étaient nulles |
| Verrou present | nouveau | les numéros de flip arrivent à VideoOut dans l'ordre où ils sont comptés, même si deux threads présentent |

### ⚠️ Changements de comportement éprouvé, pas encore testés sur matériel

- **Suivi hors écran par image.** Chaque image conserve le numéro du flip qui l'a affichée ; acquire attend ce numéro + 1. En rotation stable, cela équivaut exactement à `n-N+2` dans SMW. La différence corrige deux cas : images d'une nouvelle swapchain jamais affichées (l'ancienne formule attendait les flips de l'ancienne swapchain) et image acquise une nouvelle fois sans present intermédiaire (ancienne attente de 200 ms ; la nouvelle n'attend pas puisqu'aucun flip ultérieur n'existe).
- **Acquire avec timeout nul** renvoie `VK_NOT_READY` si l'image est encore affichée, conformément à la spécification. Les autres timeouts gardent le comportement précédent : attente jusqu'à 200 ms, puis utilisation de l'image. Aucun portage connu ne passe 0.
- Les autres changements nouveaux ou modifiés sont indiqués dans le tableau.

## ⚖️ Licence et provenance

Le fichier fusionné ne porte **aucun en-tête de licence**. Il repose sur la lignée SSBU/SMW et sur une réimplémentation indépendante des idées. Aucune ligne n'a été reprise des fichiers Conker/Vita3K/M33 portant un en-tête GPL ; seuls des concepts et faits ont été réécrits : banques et retrait différé, support B8G8R8A8, valeur d'énumération A8R8G8B8 `0x80000000`, ETIMEDOUT `0x8002003C`, signature réelle de `sceVideoOutAddVblankEvent`, sémantique de `flip_pending` et `wait_vblank`.

Points à clarifier avant de décider de la licence du kit :

- Le fichier SSBU est couvert par la licence MIT de SSBU (ShiroKlein) ; celui de SMW par la licence MIT de SMW.
- Le squelette commun (les deux lignées sont presque identiques sur cette partie) remonte à `ps4_wsi.cpp` de Resonance (GPL-2.0) et à `PS4WSI.cpp` de Crema (dans Cemu, MPL-2.0 ; fichier sans en-tête). Si ces fichiers sont l'œuvre de leur auteur, celui-ci peut les licencier librement. Sinon, la lignée SSBU dérive aussi de GPL/MPL et la question de l'en-tête se pose également. Il faut une réponse de l'auteur, pas une modification de code.

## 🧪 Pistes de pacing non retenues

Ces pistes ne sont pas testées ; elles sont réservées à de futurs essais matériels :

- **Flip vide avant désenregistrement** (`sceVideoOutSubmitFlip(handle, -1, ...)`, `BUFFER_INDEX_BLANK` du SDK) pour libérer immédiatement une banque au lieu de la mettre en attente, et avant `vkDestroyDevice`. Aucun portage ne l'utilise.
- **`sceVideoOutSetFlipRate(30/20 Hz)`** pour les applications limitées à 30/20 fps : VideoOut conserverait chaque frame pendant un nombre pair de vblanks. Jamais essayé dans nos portages.
- **MAILBOX réel** : les flips sont déjà mis en file côté GPU et ne peuvent pas être remplacés. Il faudrait un slot CPU « dernière frame » basculé depuis un thread vblank, avec un chemin de flip CPU et un thread supplémentaire. Le comportement FIFO est conservé.
- **Réglage de latence** : acquire pourrait attendre aussi jusqu'à ce que `submitted - shown <= n` (n = 1 réduit de moitié la latence d'entrée avec 3 images, au prix du débit). Compromis non démontré ; à mesurer.
- **`sceVideoOutIsFlipPending`** pour `flip_pending()` et **`sceVideoOutWaitVblank`** pour `wait_vblank()` : présents dans les stubs OpenOrbis, jamais utilisés par nous sur matériel.
- **Deuxième file d'événements flip** (`sceVideoOutAddFlipEvent` sur deux files) pour permettre à `flip_pending()` de dormir au lieu de poller ; on ignore si VideoOut distribue l'événement aux deux.
- **Données de l'événement flip** (probablement `flipArg`) à la place de l'appel `sceVideoOutGetFlipStatus` après chaque réveil.
- **`VK_KHR_present_id` / present_wait** associés aux numéros de flip : API standard de pacing facile à ajouter au-dessus de `shown_by`, mais aucun portage ne la demande.
- **Swapchains SRGB et MUTABLE_FORMAT** ; résolution écran issue de `sceVideoOutGetResolutionStatus` au lieu d'un 1080p fixe.

## ❓ Questions ouvertes

- Unité de `OrbisVideoOutFlipStatus::ptime` (nommée temps de processus en microsecondes par le SDK ; exposée sans conversion dans `FlipInfo::flip_time`). À comparer sur matériel avec `sceKernelGetProcessTime()`.
- La suppression des sémaphores binaires n'est sûre qu'avec une seule queue. RADV PS4 expose-t-il une deuxième famille (compute) ? La prise en charge surface ne répond que pour la famille 0.
- QueueSubmit v1 avec `VkTimelineSemaphoreSubmitInfo` remplace toute la chaîne pNext par la structure timeline reconstruite (comportement SSBU ; les autres structures de la chaîne sont perdues). DXVK utilise QueueSubmit2 ; ce chemin n'est pas testé avec les timelines.
- Depuis le thread de soumission winsys, `ac_ps4_submit_flip` ne peut plus signaler un flip en échec. Un flip perdu apparaît uniquement comme timeout acquire (compteur `N timeouts` dans les statistiques) et dans le log winsys.
- Vérification de compilation : la commande donnée échoue si les en-têtes libc-overlay précèdent ceux de libc++. Elle compile sans avertissement avec `-Wall -Wextra` lorsque `$PS4_CXX_FLAGS` est placé **avant** `$PS4_BASE_FLAGS`.
