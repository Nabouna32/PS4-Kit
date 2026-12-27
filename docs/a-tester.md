# 🧪 PS4 Kit — Suivi permanent des essais PS4

> Version : 1.22 | Dernière mise à jour : 2026-12-27 18:31 (Europe/Paris)

## 📌 Résumé

[Ajouts du SDK](../CHANGELOG.md)

Chaque PR qui ajoute ou modifie une fonction actualise le journal et ce guide. Cocher uniquement le scénario observé avec une preuve liée indiquant révision, artefact, mode, résultat et date. Une fusion, une simulation ou une liaison ELF ne valide pas une exécution réelle. Benjamin confirme les résultats sur console.

## 🎮 Campagne PS4

**Candidat** — commit et SHA-256 de l’exécutable à renseigner · profil à préciser · modèle, système et date à relever.

- ⚪ Non testé ou indisponible, laisser la case vide et préciser le prérequis manquant.
- 🟢 Réussi ou 🔴 échec, cocher et ajouter à la ligne le résultat observé et un lien vers la preuve anonymisée.

Avant de changer de candidat, conserver les résultats dans l’historique Git et lier la révision précédente ici. Remettre les cases à blanc. Scinder une ligne si les profils divergent. Ouvrir une issue pour un défaut reproductible.

### Contrôles de base

Préparer un exécutable de contrôle du SDK courant avant la session. Consigner les compteurs et erreurs sans données privées. Les liens renvoient aux protocoles détaillés ou aux issues responsables.

- [ ] ⚪ **FreeType** — Inclure une police autorisée contenant « é » sous `/app0/test.ttf`. Lancer les [sondes C et C++](../samples/freetype/) en Debug et Release. Attendre 0 pour les quatre essais. Dans un paquet distinct sans police, attendre 2. Voir les [codes de retour](sdk-llvm22.md).
- [ ] ⚪ **WebP** — Avec `WEBP_ARCHIVE`, lancer les [sondes image](../samples/image/) C et C++ en Debug et Release. Attendre 0 pour les quatre essais. Le témoin sans perte doit restituer un pixel rouge et un vert opaques. Voir les [codes de retour](sdk-llvm22.md).
- [ ] ⚪ **SDL2_image** — Lancer les [sondes C et C++](../samples/image/) en Debug et Release. Attendre 0 pour les quatre essais. Les sondes vérifient la version, l’initialisation PNG et JPEG, deux pixels PNG, un pixel JPEG avec tolérance et le refus d’un PNG tronqué. Voir les [codes de retour](sdk-llvm22.md).
- [ ] ⚪ **Décodage SDL2_image** — Dans une application de contrôle, charger un PNG transparent et un JPEG avec IMG_Load. Vérifier dimensions, couleurs et transparence du PNG. Libérer les surfaces puis vérifier le refus d’un fichier vide.
- [ ] ⚪ **bzip2** — Préparer les [sondes C et C++](sdk-llvm22.md), lancer en Debug/Release. Attendre 0 pour compression/décompression buffer, streaming concaténé, refus CRC/troncature/capacité/allocation et stdio sur fichier synthétique temporaire autorisé. Relever erreurs, durée et ressources.
- [ ] ⚪ **Expat** — Préparer les [sondes XML](sdk-llvm22.md), lancer en Debug/Release. Attendre 0 pour parsing incrémental UTF-8/namespace, suspension/reprise, DTD interne, refus XML/entités externes/amplification et entropie explicite. Relever erreurs et ressources sans journaliser le sel, aucun fichier/service externe. Ne simuler aucun succès d’entropie et ne provoquer aucune panne réelle du système.
- [ ] ⚪ **CPython** — Préparer le [témoin d'intégration](sdk-llvm22.md) avec le ZIP standard du profil et son chemin autorisé explicite. Exécuter deux cycles en Debug/Release ; attendre code 0, imports, compression et refus de flux invalides, XML, SQLite, SSLContext/hash, threading, ressources ZIP/sysconfig, refus _ctypes/extension dynamique. Relever mémoire, durée, erreurs et journaux. Vérifier séparément les fichiers/chemins, sockets/TLS vers un serveur local autorisé, délais et fermeture, droits et ressources standard ; aucune extension native non qualifiée.
- [ ] ⚪ **SQLite** — Préparer une application issue du [témoin SQL](sdk-llvm22.md) sur une base synthétique dans un répertoire autorisé neuf. Exécuter Debug/Release : WAL, lecture et second écrivain BUSY, rollback/commit, refus SQL/chemin/contrainte, FTS/JSON/RTree/Geopoly/math/Session, temporaire mémoire, mmap_size, intégrité, réouverture et lecture d’une base synthétique créée avec une version antérieure. Exiger code 0, relever fsync/verrous/erreurs ; ne jamais utiliser une base utilisateur.
- [ ] ⚪ **SQLite VFS** — Dans un répertoire physique autorisé avec deux bases synthétiques, vérifier le résultat de HAS_MOVED avant/après déplacement contrôlé et restauration, le refus d'une identité inconnue, deux écrivains et récupération du journal après arrêt contrôlé de l'application de test. Vérifier l'intégrité, le contenu avant/après et relever stat/fstat (device/inode), erreurs, mémoire et délais. N'utiliser aucun fichier utilisateur ni provoquer d'arrêt système ; ne cocher que les cas réellement observés.
- [ ] ⚪ **Zstandard** — Préparer les [sondes C et C++](sdk-llvm22.md), lancer en Debug/Release. Attendre 0 pour compression/décompression, streaming deux workers, erreur de capacité, troncature/checksum et dictionnaire (refus sans celui-ci). Relever erreurs, durée et ressources, sans assimiler liaison à vraie exécution.
- [ ] ⚪ **liblzma** — Préparer les [sondes C et C++](sdk-llvm22.md) et lancer en Debug/Release. Attendre 0 pour compression/décompression, refus des entrées invalides et limitations mémoire, réinitialisations multithread. Relever les erreurs et la durée ; distinguer lien et vraie exécution.
- [ ] ⚪ **Pixels** — Exécuter [les 16 conversions](../toolchain/test-pixels.c) en debug et release. Attendre un retour nul, des marges intactes et le refus des chevauchements ([#249](https://github.com/Nabouna32/PS4-Kit/issues/249)).
- [ ] ⚪ **Mixage** — Exécuter [les 131 blocs et cas limites](../toolchain/test-audio-mix.c). Vérifier l’égalité avec la référence et mesurer séparément le coût CPU ([#251](https://github.com/Nabouna32/PS4-Kit/issues/251)).
- [ ] ⚪ **Conversion PCM** — Lancer [le contrôle S16 et F32](../toolchain/test-pcm.c) dans les deux modes. Attendre un code nul pour 65 536 allers-retours, les demi-pas, le raccordement au mixeur et les refus sans écriture ([#254](https://github.com/Nabouna32/PS4-Kit/issues/254)).
- [ ] ⚪ **AudioOut** — Pour chaque sortie disponible (HDMI, casque, manette), lire un signal stéréo puis multicanal si proposé. Relever canaux, fréquence et latence. Contrôler la cadence, les sous-alimentations et la reprise après changement de sortie selon le [guide audio](audio.md) ([#214](https://github.com/Nabouna32/PS4-Kit/issues/214)).
- [ ] ⚪ **Cycle de vie** — Suivre les [trois reprises et le changement d’utilisateur](lifecycle.md). Vérifier la libération unique des ressources ([#211](https://github.com/Nabouna32/PS4-Kit/issues/211)).
- [ ] ⚪ **AVC** — Sur le nouvel export, contrôler PTS, restitution des quatre surfaces et arrêt propre en 720p et 1080p ([#93](https://github.com/Nabouna32/PS4-Kit/issues/93)). Les sondes A10 à A14 apportent déjà des mesures. L’intégration du lecteur appartient à son mainteneur.
- [ ] ⚪ **[VideoOut](videoout.md)** — À durée fixe, comparer copie compacte et par lignes puis confirmation synchrone et différée. Relever attente GPU, copie, soumission et confirmation par fenêtre valide. Faire trois pauses et reprises puis relancer sans écran noir. Ne pas réutiliser un tampon détenu.
- [ ] ⚪ **[D3D9](../samples/d3d9-test/README.md) · textures** — Déplacer le damier coloré au stick puis le recentrer avec Croix. Le damier noir et blanc reste fixe.
- [ ] ⚪ **D3D9 · découpage** — Carré coupe le motif mobile à mi-écran. Un second appui le restaure sans modifier le fond.
- [ ] ⚪ **D3D9 · transparence** — Triangle laisse voir le fond sous le motif mobile, le motif X8 reste opaque. Réappuyer pour restaurer. Si indisponible, laisser vide.
- [ ] ⚪ **GPU** — Comparer NV12 et P010 à la conversion CPU, vérifier pas, recadrage, chrominance et restitution avant réemploi. Relever durée et mémoire.
- [ ] ⚪ **Ressources** — Mesurer le [budget mémoire, temps et annulation](resource-budget.md) et vérifier le retour des ressources ([#224](https://github.com/Nabouna32/PS4-Kit/issues/224)). Relever les capacités réellement observées ([#210](https://github.com/Nabouna32/PS4-Kit/issues/210)).
- [ ] ⚪ **Runtime** — Vérifier les applications avec et sans Mesa sur le candidat retenu ([#33](https://github.com/Nabouna32/PS4-Kit/issues/33)). Conserver la preuve historique A05 pour stat.

## 🔐 Matériel ou accord spécifique requis

- [ ] ⚪ **mDNS ponctuel** — Sur réseau privé autorisé, préparer un service PC connu. Interroger depuis un port automatique, vérifier la réponse unicast puis annuler sans écoute persistante. Garder les annonces désactivées.
- [ ] ⚪ **Multicast** — A09 a constaté le refus de 5353 et 55353. Ne pas relancer A06. Si le port 5353 devient disponible, sélectionner l’interface, vérifier deux sockets, adhésion à 224.0.0.251 et échanges avec PC distincts du retour local, TTL 255. Fermer puis rouvrir le premier pendant que le second reste lié, réappliquer les options et répéter avant retrait. Consigner chaque refus.
- [ ] ⚪ **libffi (appel ABI uniquement)** — Préparer les [sondes C/C++20](network-contract.md) du candidat. Attendre 0 pour les essais d'appel mixte et retour de structure C/C++ Debug/Release ; relever ABI et erreurs. Aucune allocation ou exécution de closure sur console : API et symboles délibérément absents du profil Orbis.
- [ ] ⚪ **PKCS#11 statique (témoin expérimental)** — Préparer un paquet de contrôle dédié avec les fichiers synthétiques du [protocole de qualification](network-contract.md), le module de configuration critique et la seule ancre sous `/app0/ps4kit-proof`. Lancer la sonde ; attendre 0 et les deux cycles réussis, avec certificat étranger absent. Ne pas importer de certificat système ni tester TLS ou serveur à partir de cette seule preuve.
- [ ] ⚪ **GnuTLS statique** — Construire le préfixe autonome de contrôle selon le [contrat réseau](network-contract.md), avec la seule racine de test et la configuration critique ; lancer la sonde, attendre 0. Ensuite, avec un client de test dédié, établir TLS vers un serveur local autorisé, vérifier l’échange chiffré, puis refus du mauvais nom et d’une racine étrangère ; conserver les codes de vérification anonymisés. Aucun TLS Orbis exécuté à ce jour.
- [ ] ⚪ **libmicrohttpd HTTP/HTTPS** — Préparer une application de contrôle issue du [contrat réseau](network-contract.md), avec certificat synthétique approuvé et client local. Adapter le témoin à l'environnement d'exécution cible ; démarrer uniquement sur boucle locale, vérifier 200/401/404, Basic/Digest SHA-256 avec bons et mauvais identifiants, refus de démarrer HTTPS avec certificat invalide, refus client CA et nom incorrects. Arrêter, constater le refus de connexion TCP, redémarrer puis arrêter. Relever les erreurs et le profil. Ne pas ouvrir de port LAN sans qualification et accord séparés.
- [ ] ⚪ **OpenSSL** — Préparer une application de contrôle adaptée du [témoin](network-contract.md), avec certificat synthétique approuvé. Vérifier SHA-256, AES-GCM/tag invalide, compression zlib, TLS loopback avec CA correcte puis étrangère/nom incorrect (X509 20/62), rejet de certificat serveur invalide, arrêt TCP et redémarrage. Relever profil, erreurs, RNG/horloge, threads ; pas de réseau externe ou de clé réelle.
- [ ] ⚪ **Réseau réel** — Vérifier DNS, IPv6, perte et changement d’interface, reconnexion et refus TLS sur service autorisé ([#220](https://github.com/Nabouna32/PS4-Kit/issues/220)). La simulation locale ne couvre pas ces conditions.
- [ ] ⚪ **Périphériques** — Relever modèle, disposition et connexion USB ou Bluetooth puis vérifier branchement, événements et retrait du clavier ([#213](https://github.com/Nabouna32/PS4-Kit/issues/213)). Contrôler les capacités de manette disponibles ([#217](https://github.com/Nabouna32/PS4-Kit/issues/217)).
- [ ] ⚪ **[Détection par chemin](volumes.md)** — Comparer les emplacements avant et après branchement. Vérifier que le refus de capacité ne masque pas un dossier accessible et qu’une erreur ne supprime pas les résultats voisins. Relever état et erreur sans conclure à une éjection.
- [ ] ⚪ **Stockage** — Sur deux volumes autorisés, comparer chemins Unicode et capacités si accessibles. Lire une vidéo, effectuer un saut, fermer avant retrait puis reconnecter sans doublon. Distinguer détection et lecture ([#215](https://github.com/Nabouna32/PS4-Kit/issues/215)). Aucun transfert USB ni écriture de sauvegarde sans protocole dédié ([#216](https://github.com/Nabouna32/PS4-Kit/issues/216), [#219](https://github.com/Nabouna32/PS4-Kit/issues/219)).
- [ ] ⚪ **Écran** — Sur écran compatible et autorisé, distinguer SDR 10 bits et HDR confirmé par l’écran puis comparer les niveaux de sortie et le retour SDR ([#222](https://github.com/Nabouna32/PS4-Kit/issues/222)). La simulation ne prouve pas le HDR.

## 🔬 Études préalables, hors fonctions livrées

- [ ] ⚪ Établir droits, signatures et liaison avant comparaison des codecs audio ([#223](https://github.com/Nabouna32/PS4-Kit/issues/223)), images et polices ([#225](https://github.com/Nabouna32/PS4-Kit/issues/225)), conteneurs et streaming ([#228](https://github.com/Nabouna32/PS4-Kit/issues/228)).
- [ ] ⚪ Définir les témoins et limites de résolution pour HEVC, AV1, VP9 et 4K ([#188](https://github.com/Nabouna32/PS4-Kit/issues/188)).
- [ ] ⚪ Préparer les scénarios de dialogues et d’accessibilité ([#218](https://github.com/Nabouna32/PS4-Kit/issues/218)), de capture avec consentement ([#226](https://github.com/Nabouna32/PS4-Kit/issues/226)), de mouvement et second écran ([#227](https://github.com/Nabouna32/PS4-Kit/issues/227)).
- [ ] ⚪ Vérifier séparément la publication sur runner neuf ([#204](https://github.com/Nabouna32/PS4-Kit/issues/204)) et les critères de préversion ([#149](https://github.com/Nabouna32/PS4-Kit/issues/149)).
