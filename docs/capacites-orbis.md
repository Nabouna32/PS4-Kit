# 🧭 Capacités natives des applications Orbis

> Version : 1.28 | Dernière mise à jour : 2027-01-02 11:39 (Europe/Paris)

## 📌 Résumé

L’[export actif](sdk-llvm22.md#-promotion-vers-le-sdk-unique) contient 422 fichiers de liaison `.so` à la racine de `lib/` (inventaire vérifié le 30 décembre 2026 sur le SDK LLVM 23.1.8). Le manifeste de capacités v1 indique toujours `unknown` pour la disponibilité réelle AVC, réseau et sortie audio. La présence d'un fichier ou d'un symbole n'est pas une preuve d'exécution ou de droit d'accès.

L'audit initial de [92ad830](https://github.com/Nabouna32/PS4-Kit/tree/92ad830) portait sur 12 interfaces exportées et onze témoins applicatifs liés dans les deux langages et modes. Il reste une preuve historique. L'export 9bb7939 a ensuite fait l'objet de [844 contrôles de liaison/conversion](sdk-llvm22.md#-vérifier-chaque-bibliothèque-de-liaison), un symbole par bibliothèque et mode. Ne pas attribuer automatiquement ces essais à une autre révision ; c9cef58 est un delta additif attesté de 1bec123, pas un nouvel essai console. Le [suivi #207](https://github.com/Nabouna32/PS4-Kit/issues/207) conserve les décisions initiales, [#282](https://github.com/Nabouna32/PS4-Kit/issues/282) la couverture restante ; les essais réels sont exclusivement dans la [grille permanente](a-tester.md).

### Horodatages POSIX ordinaires (#1063)

Le SDK ne redirige plus `utimensat` vers un autre appel libc. La pile du
candidat Kodi 01.14 et son binaire attestent une boucle lorsque `utimes`
revient à `utimensat` via `futimesat`. La libc conserve désormais sa
sémantique normale, notamment une erreur explicite si l'opération n'est pas
prise en charge. Aucun nouveau droit ni accès n'est introduit.
Le témoin hôte vérifie les dates d'un fichier temporaire, la propagation de
l'erreur native et le refus d'une réintroduction du wrapper. Validation
matérielle à réaliser séparément.

## 🔍 Audit actualisé des en-têtes et liaisons

Sur l'export 0e8f8bb (manifeste 2687b157cddead797c143a6407b8bffba51b56e489fc5b6a7be67626b4d388d8), LLVM 23.1.8, **187/189 en-têtes Orbis et 33/33 en-têtes Kit** réussissent la double inclusion C17/C++20, Debug et Release. Seuls Font.h et FontFt.h restent en échec, faute de types attestés ([#974](https://github.com/Nabouna32/PS4-Kit/issues/974)). Les neuf dépendances d'#1032 et les deux conflits builtin d'#1034 sont corrigés. Le témoin #1034 réussit ses 52 contrôles syntaxiques sur l'export promu ; les 488 avertissements de déclarations héritées par mode ne constituent pas une qualification des signatures. Voir [les contrats](sdk-llvm22.md#-en-têtes-orbis-autonomes) et [les preuves réelles #1034](https://github.com/Nabouna32/PS4-Kit/issues/1034#issuecomment-8294128860).

L'ancien audit e5ea1bc portait sur 193 en-têtes de premier niveau (neuf défauts, 44/44 témoins de liaison). Le périmètre récursif #1032 inclut également les fichiers de types ; sur 7cd20b4, 174/189 Orbis en C17 et 176/189 en C++20. Ces mesures historiques ne remplacent pas la preuve actuelle et ne démontrent aucun appel matériel.

### 🔎 Déclarations historiques sans type attesté (#1036)

L'option non bloquante --prototypes-only inventorie récursivement les lignes au motif historique void nom(); (ou extern void nom();), hors commentaires, chaînes et directives. Elle vérifie le manifeste puis rapproche uniquement leurs noms des symboles définis dans les bibliothèques d'import existantes, sans compiler ou exécuter. Ne pas confondre un motif lexical avec une erreur ABI : en C++ une liste vide peut être intentionnelle ; une correspondance de nom ne prouve ni arguments, ni retours, ni disponibilité, ni autorisation.

| Indicateur | Export 0e8f8bb |
|---|---:|
| En-têtes Orbis contenant le motif | 152 |
| Occurrences / noms distincts | 13 855 / 9 064 |
| Noms avec correspondance d'import | 7 509 |
| Noms sans correspondance | 1 555 |
| Noms présents dans plusieurs bibliothèques | 258 |
| Bibliothèques d'import examinées | 422 |

Font/FontFt contiennent respectivement 121 et 2 déclarations candidates, toutes avec nom présent ; le manque de types demeure. Audio3d, Ajm et AvPlayer ont 31, 22 et 24 déclarations candidates, toutes appariées par nom, sans preuve de leur ABI. Ce relevé aide à cibler les futures améliorations et témoins ordinaires : aucune signature n'est inventée. Deux exécutions identiques ont produit le même JSON SHA-256 b058dc1fe5457179c04fd153c86df3648771a81fb87f6d33a075c6ec6a69c005 (manifeste et lignes attribués à l'export ci-dessus). Le fichier détaillé se régénère localement ; ne pas versionner un second inventaire statique qui deviendrait obsolète.

## 📦 Couverture des recettes historiques PacBrew

Le relevé [#300](https://github.com/Nabouna32/PS4-Kit/issues/300)
recense 11 recettes de chaîne et 34 portages ([suivi #282](https://github.com/Nabouna32/PS4-Kit/issues/282)).
Comparaison avec les recettes versionnées et les fournisseurs locaux du Kit au
31 décembre 2026 ; pas une importation de ces anciennes versions. Les versions
et licences actuelles restent dans les [fiches des fournisseurs](fournisseurs.md)
et leurs verrous. Le contrôle `ps4-kit info --all-providers` du SDK actif
8bf362e atteste 96 familles locales sans erreur de vérification. Le paquet
commun avc-gpl est désormais reconnu par sa fermeture source exacte
([#917](https://github.com/Nabouna32/PS4-Kit/issues/917)), sans modification
de son manifeste ni du SDK actif. Après promotion de libmodplug, le même inventaire intégral retourne zéro erreur ; la fermeture D/R est sélectionnable par le CLI. Cela ne prouve pas l'exécution des applications sur PS4.

| Groupe | Recettes historiques | État du Kit |
|---|---|---|
| Chaîne (11) | clang, libcxx, headers, musl, vars, pkg-config, create-fself, create-gp4, pkgtools, readoelf, orbis-lib-gen | LLVM et runtime actuels ; CMake/CLI et pkg-config ; outils de packaging et lecture ELF distincts. Pas d'équivalence binaire ou de qualification de chaque outil historique ; voir [#448](https://github.com/Nabouna32/PS4-Kit/issues/448) et [guide SDK](sdk-llvm22.md). |
| Socle (3) | SDL2, SDL2_image, zlib | 🟢 Versions et recettes modernes, dont SDL2_image facultative. |
| Multimédia/texte (8) | bzip2, ffmpeg, freetype, libass, libcurl, libfmt, libfribidi, tinyxml2 | 🟢 Fournisseurs modernes ; FFmpeg générique distinct du profil Kodi. |
| Interface (3) | SDL2_mixer, SDL2_ttf, glm | 🟢 Recettes modernes qualifiées ; extensions SDL liées au SDL2 actif. |
| Audio (7) | flac, libogg, libopus, libsamplerate, libvorbis, mpg123, opusfile | 🟢 Pile Xiph et fournisseurs distincts ; restrictions par profil. |
| Images/vidéo (4) | libjpeg-turbo, libpng, libvpx, libwebp | 🟢 Fournisseurs et qualifications décrits dans [images](images.md) et [vidéo](video-codecs.md). |
| Données (3) | libarchive, libconfig, libjson-c | 🟢 Fournisseurs modernes ; libarchive de lecture à profil borné. |
| Cryptographie (2) | libsodium, mbedtls | 🟢 Profils H/D/R qualifiés ; mémoire protégée Sodium et TLS réel Orbis non qualifiés. [Mbed TLS](network-contract.md#-mbed-tls-430--fournisseur-statique-facultatif) |
| Audio tracker (1) | libmodplug | 🟢 [Fournisseur statique H/D/R](fournisseurs.md#-libmodplug-0892--décodage-de-modules-tracker), fournisseur actif qualifié hors console. |
| Archives MPQ (1) | libmpq | 🟢 [Recette statique 0.9.2 H/D/R](fournisseurs.md#-libmpq-092--archives), test hôte et liens Orbis ; console ⚪. |
| À étudier (2) | freegnm, libmpv | ⚪ Aucun fournisseur pérenne distinct attesté dans le Kit actuel. |

**Bilan des 34 portages : 32 représentés par une recette ou un fournisseur
qualifié hors console, deux à examiner.** Les composites SDL ne sont pas
nécessairement des familles installées indépendamment. Les 11 outils de chaîne
sont suivis séparément et non comptés comme portages livrés.

La priorité est de qualifier les composants qui ajoutent un vrai usage :
formats tracker (libmodplug qualifié ; libopenmpt, [#558](https://github.com/Nabouna32/PS4-Kit/issues/558), reste distinct),
archives MPQ (libmpq 0.9.2 validé sur hôte, pas sur console), et
bibliothèques portables selon les besoins des applications.
FFmpeg/SDL couvrent déjà une partie des usages d'un lecteur autonome ; libmpv
nécessite une étude spécifique. FreeGNM et les voies natives de rendu doivent
être évalués sur les API autorisées, pas importés à l'aveugle. Aucune
incompatibilité absolue n'est déduite d'une absence actuelle.

## 🔬 Périmètre et preuves

Inventaire statique **historique de 92ad830**, LLVM 22.1.2 sous WSL et de l’archive [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) 0.5.4 verrouillée. La [preuve JSON](evidence/orbis-capabilities.json) donne la révision, le manifeste, les noms de fichiers, les diagnostics et les résultats par import. Aucun binaire distribué ici.

| Contrôle | Résultat | Interprétation |
|---|---|---|
| Fichiers ordinaires `.so` à la racine de lib | 422 dans l’archive, 12 dans l’export | Les 12 figurent dans l’archive. Les 410 autres incluent des variantes, services système et dépendances internes. |
| En-têtes Orbis isolés | 141/163 en C11, 145/163 en C++20 | Le premier diagnostic de chaque échec est conservé. |
| En-têtes publics propres au kit | 6/6 dans chaque langage | diagnostics, window, nv12, nv12-copy, p010, videodec2 |
| Imports des témoins | 44/44 | 11 symboles × C/C++ × Debug/Release, avec contrôle par nm |
| Matériel | Aucun nouvel essai | Les résultats passés sont limités au scénario cité. |

Les onze témoins couvrent libkernel, Sysmodule, SystemService, UserService, Net, NetCtl, Pad, AudioOut, GnmDriver, VideoOut et Videodec2. LibcInternal est une dépendance du runtime sans témoin dédié. Le test exige une référence externe dans l’ELF. Il ne valide ni la signature par un appel, ni le chargement, ni les permissions. Les archives statiques (Mesa, C++, etc.), les sous-répertoires privés et les types internes sont exclus des décomptes. L’inventaire ne mesure pas toutes les fonctions du système installé. Aucun relevé de firmware ou de données de console.

## ⚠️ Deux défauts à traiter avant d’élargir l’export

**Titre et diagnostic historiques : ces deux défauts ont depuis été corrigés.**

- **Videodec2 (historique)**. En C++, inclure `<orbis/Videodec2.h>` puis `<ps4-kit/videodec2.h>` provoque un conflit sur `sceVideodec2QueryComputeMemoryInfo`. Utiliser uniquement [le contrat du kit](videodec2.md). Une déclaration sans paramètres et sans retour exploitable ne documente pas le contrat natif. [#208](https://github.com/Nabouna32/PS4-Kit/issues/208) a été résolue par #230 : huit inclusions croisées et neuf imports en C/C++ Debug/Release, sans déduire les signatures HEVC/Reset ni prétendre une exécution réelle.
- **Dépendances d’inclusion (historique)**. `Net.h` seul échoue sur `size_t`. Le témoin se lie avec `<stddef.h>` avant cet en-tête. Les cas incluent aussi bool, des types non déclarés, des fichiers absents (Font, Usbd) et des conflits avec les primitives du compilateur. Un échec isolé peut signaler un prérequis à documenter. [#209](https://github.com/Nabouna32/PS4-Kit/issues/209) a été résolue par #231 : les échecs isolés ont été réduits de 22 à 15 en C et de 18 à 13 en C++, avec 44 liaisons identiques. Les [adaptations d’en-têtes](sdk-llvm22.md#-en-têtes-orbis-autonomes) versionnent les inclusions nécessaires ; Usbd est corrigé dans l’export actif (#874) ; libusb et Font restent à qualifier séparément (#216/#225). La faute de type JpegEnc est corrigée selon le [guide images](images.md). Ces résultats sont ceux des révisions vérifiées, pas de nouveaux décomptes sur c9cef58.

## 🧩 Matrice de décision

P0 protège les consommateurs existants. P1 couvre les contrats partagés et les besoins immédiats. P2 compare les voies techniques. P3 exige une justification d’usage ou du matériel particulier. Les priorités et les références ci-dessous proviennent de l’audit initial : une issue liée peut être historique ou clôturée. Les issues ouvertes portent les critères techniques restants ; la [grille permanente](a-tester.md) porte les essais matériels à venir, indépendamment de la clôture des issues.

| Domaine | Preuve et limite | Suite |
|---|---|---|
| Disponibilité | Un en-tête peut exister sans bibliothèque. Séparer présence, liaison, disponibilité à la demande et erreur native. | P1 [#210](https://github.com/Nabouna32/PS4-Kit/issues/210) |
| Vie de l’application | SystemService, UserService et Sysmodule liés. Événements, changement d’utilisateur et reprise à vérifier ensemble. | P1 [#211](https://github.com/Nabouna32/PS4-Kit/issues/211) |
| Découverte LAN | [A09](https://github.com/Nabouna32/PS4-Kit/issues/166) démontre le multicast bidirectionnel à port automatique. Refus des ports fixes 5353 et 55353, y compris via sceNetBind. Cause inconnue. | P1 [#212](https://github.com/Nabouna32/PS4-Kit/issues/212) |
| Clavier, souris et Bluetooth | Keyboard et Mouse distincts de Pad. BluetoothHid.h donne un prototype insuffisant. Aucune preuve de radio générique ni d’appairage applicatif. | P1 [#213](https://github.com/Nabouna32/PS4-Kit/issues/213) |
| Sorties audio | AudioOut lié. Étudier PCM, horloge, casque, routage et HDMI avant les codecs. La capacité HID ne renseigne pas sur le transport audio. | P1 [#214](https://github.com/Nabouna32/PS4-Kit/issues/214) |
| Stockage amovible | statvfs testé sur hôte. Volumes visibles, permissions, retrait et reconnexion restent à qualifier avec [#33](https://github.com/Nabouna32/PS4-Kit/issues/33). | P1 [#215](https://github.com/Nabouna32/PS4-Kit/issues/215) |
| USB direct | Usbd.h : correction d’inclusion native qualifiée en logiciel #874 ; aucun fournisseur libusb ni accès périphérique attesté. Distinguer bibliothèque portable et volumes montés. | P2 [#216](https://github.com/Nabouna32/PS4-Kit/issues/216) |
| Manettes | Pad lié. Définir événements, capteurs, retour haptique, coexistence et déconnexion au-dessus des sessions utilisateur. | P2 [#217](https://github.com/Nabouna32/PS4-Kit/issues/217) |
| Interface et accessibilité | IME, dialogues, clavier logiciel, langues et synthèse vocale à étudier après gestion du focus et de la reprise. | P2 [#218](https://github.com/Nabouna32/PS4-Kit/issues/218) |
| Sauvegardes | SaveData et SaveDataDialog dans l’archive. Vérifier quotas, droits par utilisateur et intégrité des écritures. | P2 [#219](https://github.com/Nabouna32/PS4-Kit/issues/219) |
| Réseau | Net et NetCtl liés. IPv6, DNS, HTTP, TLS et transitions de connexion à comparer aux solutions portables. | P2 [#220](https://github.com/Nabouna32/PS4-Kit/issues/220) |
| Décodage vidéo | [AVC sur sonde](https://github.com/Nabouna32/PS4-Kit/issues/93), copie NV12 et quatre surfaces. Lecture interactive à qualifier dans le premier consommateur. Les noms HEVC dans l’archive ne prouvent aucun accès. | [4K, HEVC, AV1, VP9](https://github.com/Nabouna32/PS4-Kit/issues/188) |
| GPU | [Mesa](mesa-native.md), [VideoOut](https://github.com/Nabouna32/PS4-Kit/issues/112) et [D3D9](https://github.com/Nabouna32/PS4-Kit/issues/91) ont des preuves distinctes. Maintenir la copie jusqu’à preuve de fin de lecture GPU. | P2 [#221](https://github.com/Nabouna32/PS4-Kit/issues/221) |
| Affichage | Distinguer tampon P010, conversion, résolution de sortie, signal HDMI et HDR réel par modèle. | P2 [#222](https://github.com/Nabouna32/PS4-Kit/issues/222) |
| Audio avancé | AJM, Audio3d, Ngs2 et Audiodec repérés. Comparer coût, licences et qualité avec une voie logicielle. | P2 [#223](https://github.com/Nabouna32/PS4-Kit/issues/223) |
| Runtime | Tas, piles, priorités et temps ont des implémentations dans les sources. Vérifier ce qui est livré et comparer Fiber, Ult, Fios2 et RTC aux primitives portables. | P2 [#224](https://github.com/Nabouna32/PS4-Kit/issues/224) |
| Images et textes | JPEG, PNG, polices et glyphes. Vérifier types, dépendances et avantage face aux bibliothèques portables. | P3 [#225](https://github.com/Nabouna32/PS4-Kit/issues/225) |
| Acquisition | Micro, caméra, profondeur et capture de sa propre application. Consentement, signalisation et arrêt avant tout essai. | P3 [#226](https://github.com/Nabouna32/PS4-Kit/issues/226) |
| Accessoires | Move, HMD, suivi VR et second écran. Distinguer contrôle applicatif et services pris en charge par la console. | P3 [#227](https://github.com/Nabouna32/PS4-Kit/issues/227) |
| Lecteur simple | AvPlayer, streaming et conteneurs. Comparer à l’utilisation directe de Videodec2 sur contenus libres. | P3 [#228](https://github.com/Nabouna32/PS4-Kit/issues/228) |

## 📡 Conséquence pour les applications de réception audio

La [RFC 6762 §5.1](https://www.rfc-editor.org/rfc/rfc6762#section-5.1) permet une question ponctuelle depuis un port éphémère avec réponse unicast. Ce chemin reste à tester. La découverte continue et la publication [DNS-SD](https://www.rfc-editor.org/rfc/rfc6763) exigent des preuves séparées. Garder les annonces désactivées tant que [#166](https://github.com/Nabouna32/PS4-Kit/issues/166) reste sans solution qualifiée. Une application peut préparer ses enregistrements RAOP et sa résolution DACP hors réseau. Les protocoles de lecture, dont AirTunes et AirPlay, appartiennent aux consommateurs.

## 🧱 Critères d’exposition

1. Préférer les interfaces applicatives documentées et portables. Vérifier provenance, licence et besoin avant tout ajout.
2. Isoler les dépendances facultatives, à l’image de Videodec2. Tester présence et absence du module, C/C++, Debug/Release, erreur et nettoyage. Ne charger aucun service pour inventorier un poste.
3. Établir la propriété des ressources et le comportement en cas de perte. Comparer les coûts au témoin portable. Une voie indisponible doit être signalée explicitement.
4. Qualifier chaque scénario autorisé par modèle et version de système avant d’annoncer un support matériel. Exclure les services privés du shell, les comptes et transactions PSN, les interfaces de maintenance et les modules réservés. Une fonction protégée ne peut être étudiée que via un contrat officiel accessible et autorisé ([#335](https://github.com/Nabouna32/PS4-Kit/issues/335)), sans contournement de protection. Aucun accès ne se déduit d’un nom de fichier.

## 🔁 Reproduire sur un export local de confiance

```bash
python3 -B toolchain/audit-capabilities.py "$SDK" "$OPENORBIS_ARCHIVE" > audit.json
# Audit récursif des inclusions seules, séparé par mode :
python3 -B toolchain/audit-capabilities.py "$SDK" "$OPENORBIS_ARCHIVE" --recursive-headers --header-mode debug --headers-only > headers-debug.json
python3 -B toolchain/audit-capabilities.py "$SDK" "$OPENORBIS_ARCHIVE" --recursive-headers --header-mode release --headers-only > headers-release.json
python3 -B toolchain/audit-capabilities.py "$SDK" "$OPENORBIS_ARCHIVE" --prototypes-only > prototypes.json
# Comparaison uniquement si l'export est celui de la preuve historique :
cmp docs/evidence/orbis-capabilities.json audit.json
```

Depuis #1021, l’audit reprend la résolution LLVM de sync-sdk pour un export du runtime courant. Il trouve l’installation locale qualifiée ou le PATH existant, sans changer l’environnement du shell ni télécharger d’outil. Pour un export historique dont le verrou diffère, fournir son propre PATH de révision : aucun LLVM courant substitué. Les diagnostics sont sur stderr et seul le JSON va sur stdout. Un compilateur manquant reste une erreur explicite.

Utiliser le même export et l’archive du [verrou](../toolchain/orbis-runtime.lock) pour une comparaison exacte. Le script contrôle le manifeste et l’empreinte de l’archive. Il compile isolément en Debug les fichiers .h de premier niveau des deux dossiers puis lie les témoins dans les deux modes avec stddef.h. Les diagnostics sont des données d’audit. Pour un autre export, examiner les différences au lieu d’exiger une empreinte identique.

## 🔌 Requête de capacités v1

Depuis #210, le manifeste v2 ajoute `capabilities.version = 1` et les entrées `features.video_avc`, `network` et `audio_out`. Chacune référence le fichier d’en-tête et la bibliothèque de liaison contrôlés dans l’inventaire. La disponibilité réelle reste `unknown` dans le manifeste. Sans section, traiter l’ancien export comme non renseigné et recompiler avec le nouveau SDK pour appeler la v1.

```c
#include <ps4-kit/capabilities.h>
Ps4KitCapabilityV1 video = ps4_kit_query_v1(PS4_KIT_VIDEO_AVC, 0, 0);
```

`header` et `library` décrivent le SDK complet au moment de la compilation. Une fonction inconnue renvoie trois états inconnus. La requête ne lance aucune opération système. Pour une observation, passer une fonction `Ps4KitProbe` et son contexte. Elle est appelée une fois par requête reconnue. Elle peut lire le dernier résultat d’ouverture de la ressource et retourner disponibilité, absence, refus, occupation, panne ou état inconnu avec le code natif intact. Le consommateur choisit le moment de la mesure et invalide ses observations à la reprise. Ne pas déduire un état de droits d’un code non identifié.

## 📍 Résolution mDNS ponctuelle

`<ps4-kit/mdns.h>` fournit le format des paquets et leur validation sans ouvrir de socket. Cette API traite les réponses unicast classiques de la [RFC 6762 §6.7](https://www.rfc-editor.org/rfc/rfc6762#section-6.7). Elle ne remplace ni un navigateur de services ni un annonceur. Voir [le témoin](../toolchain/test-mdns.c).

1. Initialiser `Ps4MdnsQuery` à zéro. Choisir un identifiant par requête, un type et une échéance monotone en millisecondes. Fournir le nom DNS non compressé, longueurs de libellés et zéro final inclus. Un libellé d’instance peut contenir un point.
2. Appeler `ps4_mdns_encode`. Sur réseau autorisé uniquement, envoyer depuis un port UDP éphémère vers 224.0.0.251:5353 sur une interface choisie. Contrôler interface, provenance locale, port source 5353 et destination unicast de la réponse avant décodage. Le transport appartient à l’application.
3. Appeler `ps4_mdns_decode` avec le temps courant et un tableau distinct du paquet. Exploiter seulement le nombre de résultats indiqué sur succès. L’identifiant, la question, le propriétaire et le type doivent correspondre. Les données TXT et adresses empruntent la mémoire du paquet. Copier avant réutilisation. Une réponse tronquée ne livre aucun résultat.

**Transport candidat #869** — `<ps4-kit/mdns_transport.h>` rassemble désormais les étapes socket dans une transaction IPv4 explicite : initialiser une instance neuve, ouvrir sur l’adresse/netmask choisis, envoyer une question au groupe standard depuis le port attribué automatiquement, lire au plus un paquet par appel non bloquant, fermer à expiration, annulation ou arrêt. Durée maximale 5 s, paquet 4 096 octets, 32 résultats par paquet ; filtre du sous-réseau et port source 5353 avant décodage. Aucun enregistrement emprunté ne survit à la réutilisation du tampon. ID frais et temps monotone fournis par le consommateur. Les réponses sont des données de découverte non authentifiées ; elles n’autorisent aucune connexion automatique. Aucune adhésion multicast ni annonce/écoute continue. Le transport est compilé et lié mais reste à exporter puis à tester sur réseau privé ; ce n’est pas encore un navigateur DNS-SD Kodi.

4. Suivre PTR vers l’instance puis SRV et TXT sur cette instance, enfin A et AAAA sur la cible SRV. Chaque demande possède sa propre question. Ignorer les sections additionnelles pour la résolution. Un SRV vers la racine indique un service indisponible. Le consommateur choisit entre plusieurs résultats et vérifie leurs données avant usage.
5. Invalider les résultats à `expires_ms` (maximum 10 secondes) ou immédiatement si `withdrawn` vaut 1. Pour annuler, marquer `cancelled` avant le prochain appel et interrompre l’attente réseau côté transport. Sérialiser ces accès.

**Preuves**. Tests ASan/UBSan hors réseau externe, noms compressés, paquets tronqués, retrait, expiration et échange UDP unicast sur boucle locale. Le témoin utilise deux ports automatiques et une réponse synthétique. Le test sur PS4 avec un répondant autorisé reste suivi dans [#212](https://github.com/Nabouna32/PS4-Kit/issues/212). Maintenir les annonces désactivées.

## 🧭 Noyau, fréquence, température et compteurs CPU

Le [témoin système #608](../samples/system-info-check/README.md) distingue six relevés `sysctlbyname` ordinaires. Vingt cas de validation sur hôte ASan/UBSan et ELF D/R liés ; aucune lecture matérielle ni nouvelle API de production. Les unités ne sont pas déduites de FreeBSD, le GPU n'est pas mesuré, aucun pourcentage CPU n'est calculé sur un instantané. Le témoin Debug fournit le relevé ; les champs restant à qualifier ne deviennent pas disponibles dans Kodi par cette seule liaison.



Le contrat C/C++ `<ps4-kit/firmware.h>` expose le code numérique et, si elle est valide, l'étiquette textuelle retournée par `sceKernelGetSystemSwVersion`. Il contrôle la taille de l'ABI (40 octets) et ne traduit pas un numéro de firmware en version de noyau. La [sonde platform-check](../samples/platform-check/README.md#-résultats-matériels--29122026-2352-europeparis) a effectivement observé un code valide sur la PS4 de Benjamin ; le nouvel en-tête n'a pas encore été exécuté sur la console.

```c
#include <ps4-kit/firmware.h>

Ps4KitFirmwareInfo info;
Ps4KitFirmwareStatus status;
int rc = ps4_kit_firmware_info(&info, &status);
// rc == 0 : info.version est rapporté par le firmware.
// info.has_label : info.label est une chaîne numérique pointée valide.
// rc != 0 : info reste inchangé ; status.native_rc indique le code natif.
```

- Un retour natif non nul vaut `EIO` et garde le code original ; le code numérique nul vaut `EINVAL`. Aucun écrasement de la sortie en cas d'échec obligatoire.
- Une étiquette absente, non terminée ou mal formée reste indisponible (`has_label=0`, `label_error=EINVAL`) même si le code numérique est valide. Aucun repli inventé, aucune journalisation. Le contrat de fournisseur générique #657 exige un terminateur réellement écrit : un tampon partiel n’est plus complété implicitement par des zéros. L’initialisation de la structure native reste inchangée. Ancien défaut reproduit ; huit longueurs (0 à 7 octets) testées en plus du témoin existant, ASan/UBSan C11/C++20. Liaisons Orbis D/R C/C++ avec en-tête candidat et SDK 1813019 : 789 712/790 696 et 763 920/763 968 octets. Pas de nouvel essai console.
- Qualification #608 : tests hôte C11/C++20 sous ASan/UBSan, liens Orbis C/C++ Debug/Release avec l'export 1813019 et LLVM 23.1.8, import exact vérifié. Recette d'export et contrôles natifs intégrés ; présents dans l’export actif 958be85 ; le helper firmware générique reste à consommer par Kodi. Noyau/températures restent distincts et non qualifiés.

## 🧠 Capacité mémoire du titre · #636

`<ps4-kit/memory.h>` utilise uniquement les relevés applicatifs natifs de capacité (signatures corrigées #632). Il ne réserve ni ne lit le contenu d'une plage. Le pool direct, la mémoire flexible disponible et la RAM physique totale sont des notions différentes.

```c
#include <ps4-kit/memory.h>

Ps4KitDirectMemory direct;
Ps4KitMemoryStatus status;
if (ps4_kit_direct_memory(&direct, &status) == 0) {
    // direct.total_bytes, free_bytes et largest_free_bytes : pool direct du titre.
}
uint64_t flexible;
if (ps4_kit_flexible_memory(&flexible, &status) == 0) {
    // Quantité flexible disponible rapportée, pas de total ni pourcentage.
}
```

Le helper Orbis `ps4_kit_main_heap_capacity()` (#1001) expose en octets la
capacité du tas principal effectivement fourni par l'allocateur Kit, via
le symbole existant `ps4rt_heap_size`. Il ne modifie ni les options du tas,
ni le démarrage ni les protections. Zéro signifie indisponible : ce n'est
ni une quantité libre, ni la RAM du système, ni le pool graphique. Le
consommateur peut calculer son propre budget de cache à partir de cette
capacité ; les limites de ses autres consommateurs restent indépendantes.
Les liens C/C++ D/R sont vérifiés sans exécuter de programme sur console.

Le parcours direct observe des intervalles disjoints alignés sur 16 Kio ; 64 intervalles en attente, au plus 256 requêtes. En cas d'erreur native, de valeur incohérente ou de budget épuisé, la sortie reste inchangée : aucune somme partielle n'est présentée. `status.native_rc`, `validation_error`, `queries` et `empty_ranges` séparent les résultats. Un résultat n'est pas atomique ; la mémoire peut évoluer durant les relevés. Le cache et la présentation relèvent de l'application. Un retour flexible réussi avec zéro octet reste une mesure valide.

✅ Hôte C11/C++20 sous ASan/UBSan, cas fragmentés et bornes ; quatre liens Orbis D/R avec SDK 1813019 et les en-têtes candidats, imports exacts. ✅ Export actif 958be85 et adoption du pool direct par [Kodi #991](https://github.com/Nabouna32/Kodi-PS4/pull/991), commit fusionné `2b852212` : parcours et déclarations locaux supprimés, 26 cas avec le vrai en-tête du Kit, 26 avec le double du contrat, lien Kodi Debug et CI réussis. La mémoire flexible reste une mesure indépendante et n’est pas assimilée à la RAM globale. ⚪ Aucun relevé matériel de cette nouvelle API n’a été exécuté.
