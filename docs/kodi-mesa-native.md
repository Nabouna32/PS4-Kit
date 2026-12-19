# Mesa EGL natif pour Kodi

Version 1 · 2026-12-15 03:21 (Europe/Paris)

## Résumé

Profil candidat distinct de la qualification hors écran, avec le presenter
VideoOut de #16 et la base Mesa 26.0.8 de #10. Il compile et lie une sonde
fenêtre EGL et la sonde GLES3 pbuffer existante. Pas de lancement matériel,
de paquet, de validation fonctionnelle de Kodi ou de promotion du SDK.

## Contrat graphique

- Activer le profil Meson `ps4-kodi-offscreen=true` et
  `ps4-kodi-videoout=true`. Le profil précédent reste disponible sans
  cette deuxième option ; le WSI historique du kit n'est pas utilisé.
- `eglGetDisplay(EGL_DEFAULT_DISPLAY)` conserve les configs pbuffer et
  expose aussi les configs fenêtre RGBA8 UNORM. Une fenêtre native est
  identifiée par `(EGLNativeWindowType)(uintptr_t)1` ; une seule fenêtre
  possède VideoOut. Les pbuffers n'ouvrent pas VideoOut. Le display
  surfaceless explicite reste distinct.
- La fenêtre candidate est fixe, 1920 × 1080, deux images et mode FIFO
  opaque. Pas de redimensionnement, de nouveau swapchain natif sur un ancien
  swapchain, de HDR ni de zéro-copie dans ce lot.
- Kopper/Zink sélectionne une surface WSI privée, sans présentation
  asynchrone. Les sémaphores de présentation sont transmis à WSI, qui
  enchaîne le blit GPU vers un buffer CPU mappé, la barrière GPU → CPU,
  la fence, puis le presenter VideoOut. Les slots scanout sont des
  allocations distinctes des images Vulkan.
- Les attentes natives explicites (fence WSI, flip et drain du presenter)
  ont un plafond de 250 ms chacune. Un échec est remonté au pont, puis au
  chemin Vulkan/EGL ; une présentation ambiguë interdit la réutilisation.
  Un échec de libération peut maintenir les allocations réservées. Les
  autres chemins internes de Mesa/RADV, notamment la destruction du
  périphérique après perte GPU, ne sont pas qualifiés sur matériel.

## Qualification reproductible

Suivre la [préparation Mesa hors écran](kodi-mesa-offscreen.md), puis
appliquer les trois patches de `gpu/mesa-kodi-native-patches/` dans
l'ordre du [verrou natif](../gpu/kodi-mesa-native.lock.json). Réutiliser
les entrées verrouillées et le cache existant. Ne pas modifier le checkout
Mesa utilisé par un autre build. Le script vérifie les empreintes, rejoue
les 44 patches dans un index privé et construit 19 archives statiques
Orbis dans `build-mesa-native` (séparé du build hors écran).

```bash
python3 -B gpu/qualify-kodi-mesa.py --native-videoout \
  --workspace "$WORK" --runtime "$RUNTIME" \
  --c-inputs "$C_INPUTS" --openorbis-archive "$OPENORBIS" \
  --kodi "$KODI" --output "$OUTPUT" --jobs "$(nproc)"
```

OUTPUT doit être neuf. Les objets et ELF sont locaux, jamais distribués par
cette commande. Les deux ELF ont 150 imports forts chacun, tous associés
aux interfaces vérifiées. Deux liens réalisés dans des dossiers neufs à
partir des mêmes archives ont donné des ELF identiques octet pour octet.
Ce n'est pas une preuve de deux reconstructions indépendantes de Mesa.

37 scénarios de tests hôte (ASan/UBSan) exercent le coeur, l'adaptateur et
le pont avec pilote/fence simulés : 29 régressions et huit nouveaux cas
de présentation réussie, refus d'un second propriétaire, erreurs GPU,
status et submit, timeout d'affichage, fermeture et quarantaine.
17 tests complémentaires de préparation runtime, lien et TLS passent.
Les tests hôte n'exécutent pas l'implémentation EGL/Zink/RADV complète ;
la propagation dans cette chaîne est vérifiée par revue de code et lien,
pas par exécution.

Voir [les preuves](evidence/kodi-mesa-native.json) pour les SHA exacts,
empreintes, imports et résultats. Le témoin
`native-graphics.elf` crée une fenêtre EGL, demande un contexte GLES3
et alterne neuf clear rouge/vert/bleu avec contrôle de retour de
`eglSwapBuffers`. Ne pas lancer ces ELF dans WSL.

## Étapes suivantes

Intégrer le candidat dans la consommation CMake de Kodi Piers RC2 et
préparer le témoin natif pour une session de laboratoire autorisée.
Sur PS4 réelle, vérifier l'ordre des couleurs, les flips, les fences et
l'arrêt sans libération prématurée. Le choix FIFO + copie privilégie une
référence de correction, non une performance mesurée. Le zéro-copie sera
comparé après cette validation. Suivi : #1, Nabouna32/Kodi-PS4#237,
Nabouna32/Kodi-PS4#274.

### GFX9 — fenêtres RGBA pour le chargeur Kopper VideoOut

Sans image loader, dri_loader_get_cap renvoie zéro et DRI écarte le
RGBA8888_UNORM requis par VideoOut. Le patch 0004 autorise ce format
uniquement pour le chargeur privé sans détourner la récupération des
tampons dans Kopper. Les fenêtres double tampon passent avant les
pbuffers afin de réserver leurs emplacements DRI. Les pbuffers simple
tampon restent à vérifier sur cible avec les compteurs DRI et EGL.

Les patches ont été rejoués et les deux objets recompilés pour GFX9.
Les preuves historiques du SDK concernent encore la révision précédente.

### GFX10 — RADV et présentation privée

Sur GFX9, le premier appel de support de surface depuis Kopper a sauté
à zéro. RADV initialise WSI et lie ses tables, mais les gardes des
plateformes de bureau excluaient les extensions sur Orbis. Le patch 0005
expose KHR_surface et KHR_swapchain pour HAVE_PS4_KODI_VIDEOOUT et active
la liaison mémoire des images de swapchain. Il conserve le chemin privé
wsi_kodi_create_surface et ne demande aucune extension de bureau.

Kopper vérifie les extensions activées et les neuf entrées utilisées dans
la table Zink et auprès du pilote, car un stub peut être non nul. Il trace
support, modes, capacités, création, images, acquisition et présentation.
Le backend exige deux images RGBA8 UNORM, FIFO, 1920 × 1080 et une copie
vers un tampon CPU. Le pont attend la fence GPU puis la fin du flip.
Conserver la mise en quarantaine en cas de perte du périphérique.

Rejeu complet vérifié sur l'arbre a5ea623f79472ec6784468a51999c78ddda09921.
Le relink privé et les 29 scénarios hôtes du presenter ne qualifient
ni un export SDK complet ni le rendu matériel.

### GFX11b — suspension après une rafale courte

Sur GFX10, la fermeture depuis le menu PS4 a produit une faute asynchrone
0xa0d0c00a (CPU_FAULT_SUBMITDONE_TIMEOUT_IN_SUSPEND_ASYNC). Le système
attendait submitDone. Le presenter VideoOut soumet ses flips séparément.
La règle du pilote (flip ou 4 ms) pouvait laisser la dernière soumission
sans notification quand le thread se rendormait. Le patch 0006 vérifie
aussi la fin de file sous le verrou du producteur, puis appelle submitDone
hors verrou. La limite de 4 ms reste active sous charge. Le chemin non
VideoOut conserve son comportement. Le test gpu/test-kodi-submit-done.py
exerce les deux chemins avec une fonction simulée et le compteur circulaire.

Contrôler sur PS4 le premier résultat GNM, le coût des appels supplémentaires,
la suspension après inactivité, la reprise et la fermeture depuis le menu
système. Une fermeture interne Kodi est un essai distinct.
