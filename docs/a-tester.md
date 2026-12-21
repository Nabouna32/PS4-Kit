# 🧪 PS4 Kit — Vérifications en attente

> Version : 1.1 | Dernière mise à jour : 2026-12-21 11:27 (Europe/Paris)

## 📌 Résumé

[Ajouts du SDK](../CHANGELOG.md) · [Suivi transversal](https://github.com/Nabouna32/PS4-Kit/issues/252)

Chaque PR qui ajoute ou modifie une fonction actualise le journal et ce guide. Cocher uniquement le scénario observé avec une preuve liée indiquant révision, artefact, mode, résultat et date. Une fusion, une simulation ou une liaison ELF ne valide pas une exécution réelle. Benjamin confirme les résultats sur console.

## 🎮 Prochaine session PS4 autorisée

Préparer un exécutable de contrôle du SDK courant avant la session. Consigner les compteurs et erreurs sans données privées. Les liens renvoient aux protocoles détaillés ou aux issues responsables.

- [ ] **Pixels** — Exécuter [les 16 conversions](../toolchain/test-pixels.c) en debug et release. Attendre un retour nul, des marges intactes et le refus des chevauchements ([#249](https://github.com/Nabouna32/PS4-Kit/issues/249)).
- [ ] **Mixage** — Exécuter [les 131 blocs et cas limites](../toolchain/test-audio-mix.c). Vérifier l’égalité avec la référence et mesurer séparément le coût CPU ([#251](https://github.com/Nabouna32/PS4-Kit/issues/251)).
- [ ] **Conversion PCM** — Lancer [le contrôle S16 et F32](../toolchain/test-pcm.c) dans les deux modes. Attendre un code nul pour 65 536 allers-retours, les demi-pas, le raccordement au mixeur et les refus sans écriture ([#254](https://github.com/Nabouna32/PS4-Kit/issues/254)).
- [ ] **AudioOut** — Contrôler la cadence, les sous-alimentations et la reprise après changement de sortie selon le [guide audio](audio.md) ([#214](https://github.com/Nabouna32/PS4-Kit/issues/214)).
- [ ] **Cycle de vie** — Suivre les [trois reprises et le changement d’utilisateur](lifecycle.md). Vérifier la libération unique des ressources ([#211](https://github.com/Nabouna32/PS4-Kit/issues/211)).
- [ ] **AVC** — Sur le nouvel export, contrôler PTS, restitution des quatre surfaces et arrêt propre en 720p et 1080p ([#93](https://github.com/Nabouna32/PS4-Kit/issues/93)). Les sondes A10 à A14 apportent déjà des mesures. L’intégration du lecteur appartient à son mainteneur.
- [ ] **Rendu** — Mesurer les confirmations VideoOut ([#112](https://github.com/Nabouna32/PS4-Kit/issues/112)), les textures et erreurs D3D9 ([#91](https://github.com/Nabouna32/PS4-Kit/issues/91)), puis la conversion GPU et la restitution des surfaces ([#221](https://github.com/Nabouna32/PS4-Kit/issues/221)). Comparer au témoin CPU.
- [ ] **Ressources** — Mesurer le [budget mémoire, temps et annulation](resource-budget.md) et vérifier le retour des ressources ([#224](https://github.com/Nabouna32/PS4-Kit/issues/224)). Relever les capacités réellement observées ([#210](https://github.com/Nabouna32/PS4-Kit/issues/210)).
- [ ] **Runtime** — Vérifier les applications avec et sans Mesa sur le candidat retenu ([#33](https://github.com/Nabouna32/PS4-Kit/issues/33)). Conserver la preuve historique A05 pour stat.

## 🔐 Matériel ou accord spécifique requis

- [ ] **Réseau privé** — Après [#235](https://github.com/Nabouna32/PS4-Kit/issues/235), observer une réponse unicast à la requête mDNS ([#212](https://github.com/Nabouna32/PS4-Kit/issues/212)). A09 confirme les ports automatiques. Les ports fixes 5353 et 55353 ont été refusés. Garder les annonces désactivées et différer partage et réouverture jusqu’à résolution de [#166](https://github.com/Nabouna32/PS4-Kit/issues/166). Ne pas relancer A06 ([#175](https://github.com/Nabouna32/PS4-Kit/issues/175)).
- [ ] **Réseau réel** — Vérifier DNS, IPv6, perte et changement d’interface, reconnexion et refus TLS sur service autorisé ([#220](https://github.com/Nabouna32/PS4-Kit/issues/220)). La simulation locale ne couvre pas ces conditions.
- [ ] **Périphériques** — Après inventaire [#236](https://github.com/Nabouna32/PS4-Kit/issues/236), vérifier branchement, événements et retrait du clavier ([#213](https://github.com/Nabouna32/PS4-Kit/issues/213)). Contrôler les capacités de manette disponibles ([#217](https://github.com/Nabouna32/PS4-Kit/issues/217)).
- [ ] **Stockage** — Comparer chemins, capacité et retrait en lecture seule ([#215](https://github.com/Nabouna32/PS4-Kit/issues/215)). Aucun transfert USB ni écriture de sauvegarde sans protocole dédié ([#216](https://github.com/Nabouna32/PS4-Kit/issues/216), [#219](https://github.com/Nabouna32/PS4-Kit/issues/219)).
- [ ] **Écran** — Sur écran compatible, comparer les niveaux de sortie et le retour SDR ([#222](https://github.com/Nabouna32/PS4-Kit/issues/222)). La simulation ne prouve pas le HDR.

## 🔬 Études préalables, hors fonctions livrées

- [ ] Établir droits, signatures et liaison avant comparaison des codecs audio ([#223](https://github.com/Nabouna32/PS4-Kit/issues/223)), images et polices ([#225](https://github.com/Nabouna32/PS4-Kit/issues/225)), conteneurs et streaming ([#228](https://github.com/Nabouna32/PS4-Kit/issues/228)).
- [ ] Définir les témoins et limites de résolution pour HEVC, AV1, VP9 et 4K ([#188](https://github.com/Nabouna32/PS4-Kit/issues/188)).
- [ ] Préparer les scénarios de dialogues et d’accessibilité ([#218](https://github.com/Nabouna32/PS4-Kit/issues/218)), de capture avec consentement ([#226](https://github.com/Nabouna32/PS4-Kit/issues/226)), de mouvement et second écran ([#227](https://github.com/Nabouna32/PS4-Kit/issues/227)).
- [ ] Vérifier séparément la publication sur runner neuf ([#204](https://github.com/Nabouna32/PS4-Kit/issues/204)) et les critères de préversion ([#149](https://github.com/Nabouna32/PS4-Kit/issues/149)).
