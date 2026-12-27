# Mesa EGL natif

> Version : 1.4 | Dernière mise à jour : 2026-12-27 22:15 (Europe/Paris)

## 📌 Résumé

Ce profil relie EGL à VideoOut via Mesa 26.0.8. La qualification produit
deux exécutables Orbis, une sonde de fenêtre native et une sonde hors écran.
Le pilote simulé permet de vérifier les erreurs de présentation sur hôte.

## 🎨 Contrat graphique

- Activer le profil Meson `ps4-orbis-offscreen=true` et
  `ps4-orbis-videoout=true`. Le profil précédent reste disponible sans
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

## 🛠️ Qualification reproductible

Suivre la [préparation Mesa hors écran](mesa-offscreen.md), puis
utiliser la commande ci-dessous. Elle rejoue les correctifs dans l’ordre du
[verrou natif](../gpu/orbis-mesa-native.lock.json) dans un index privé.
Réutiliser le cache et séparer les sorties du profil hors écran.

```bash
./ps4-kit mesa --native-videoout \
  --workspace "$WORK" --runtime "$RUNTIME" \
  --c-inputs "$C_INPUTS" --openorbis-archive "$OPENORBIS" \
  --output "$OUTPUT" --jobs "$(nproc)"
```

`OUTPUT` doit être neuf. Les objets et ELF restent locaux. Le pilote simulé
exerce la propriété des images, les erreurs GPU, les délais de confirmation
et la fermeture. Ces tests hôte ne font pas tourner la pile graphique complète.

Voir [la preuve actuelle du SDK](evidence/orbis-mesa-abi.json) (la [preuve historique](evidence/orbis-mesa-native.json) reste archivée) pour les SHA exacts,
empreintes, imports et résultats. Le témoin
`native-graphics.elf` crée une fenêtre EGL, demande un contexte GLES3
et alterne neuf clear rouge/vert/bleu avec contrôle de retour de
`eglSwapBuffers`. Ne pas lancer ces ELF dans WSL.

## 🧩 Rôle des correctifs natifs

| Composant | Garantie recherchée |
|---|---|
| Kopper | Réserver le format RGBA8 à la fenêtre native et préserver les pbuffers. |
| RADV | Exposer les extensions de surface et de swapchain du chemin privé sans dépendance de bureau. |
| File GPU | Signaler la fin d’une rafale même si le producteur se rendort. |
| [VideoOut](videoout.md) | Privilégier la mémoire en cache pour la relecture et attendre la fin d’utilisation avant recyclage. |

## 🎮 Vérifications sur PS4

- [ ] Contrôler les couleurs, la succession des images et le retour de `eglSwapBuffers`.
- [ ] Vérifier séparément les pbuffers et la fenêtre native.
- [ ] Mesurer la fin de soumission GPU et contrôler la libération des tampons en cas d’erreur.
- [ ] Tester suspension après inactivité, reprise et fermeture depuis le menu système puis depuis l’application.

## 🔍 Cohérence des preuves

La CI vérifie la preuve Mesa du SDK et les verrous actuels. Le passage zlib 1.4 reconstruit Mesa dans un espace neuf avec un identifiant RADV distinct, dérivé de l'ancien identifiant et de l'archive zlib verrouillée, pour ne pas partager le cache pilote. Après modification des entrées, régénérer uniquement cette preuve. La preuve historique reste figée à son empreinte d’origine. Vérifier séparément la liaison et l’exécution sur console.
