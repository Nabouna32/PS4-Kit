# 💾 Volumes visibles et capacité disponible

> Version : 1.5 | Dernière mise à jour : 2027-01-01 22:22 (Europe/Paris)

## 📌 Résumé

`<ps4-kit/volumes.h>` examine en lecture seule les répertoires fournis par une application. Il ne monte, ne démonte et n’éjecte rien. Aucune dépendance à libusb. L’ouverture d’un répertoire ne garantit ni l’accès à tous ses fichiers ni le droit d’écriture.

## 🔧 Liaison

Après `find_package(PS4Kit CONFIG REQUIRED)`, lier `PS4Kit::Volumes` ou placer `-lps4kit-volumes` après les objets via les pilotes du kit. La bibliothèque facultative utilise le fournisseur fstatvfs du runtime sur un descripteur déjà ouvert. Aucun remplacement global de statvfs. Conserver un seul fournisseur en cas de runtime reconstruit localement.

## 🛡️ Fournisseurs incomplets (#641)

Le relevé initialise les structures avant `fstat` et `fstatvfs`, en distinguant une sortie absente d’un volume réellement plein. Un retour de succès sans identité, type de fichier ou capacité complète reste une erreur. `UINT64_MAX` est réservé pour une identité et une disponibilité non renseignées dans le contrat de callbacks ; `device == 0` et `available_bytes == 0` peuvent rester légitimes. Un résultat incohérent de callback ne devient jamais une absence ni une présence confirmée. L'erreur explicite ne dépend pas d'un ancien `errno`, et l'échec de fermeture ne remplace pas l'échec initial.

Contrôle hôte ASan/UBSan C11 et C++20 : doubles système et callbacks incomplets, anciens tests volumes conservés, cas de volume plein et identité zéro ; test négatif sur l'ancien en-tête échoue. Liens ciblés du candidat Debug C 787 928/C++ 788 280 octets, Release C 763 296/C++ 763 360 octets avec SDK 1813019/LLVM 23.1.8 et nouveau header. L’export actif n’est pas modifié ; consommation à la prochaine promotion qualifiée. Pas de preuve d’accès USB ni test matériel supplémentaire.

### Fournisseur natif `statvfs` (#643)

Le wrapper runtime qui consomme le `statfs` existant valide également ses propres sorties natives avant conversion POSIX. Une valeur omise, un compteur libre supérieur au total, une conversion non représentable ou un échec natif (même sans `errno`) ne donnent plus un succès. Les compteurs signés négatifs restent convertis en zéro pour le type POSIX non signé ; un système de fichiers de taille réellement nulle peut être valide à cette couche, mais le relevé générique de volume exige une capacité non nulle. Aucune découverte de nouveau chemin. Le champ historique `f_namemax=255` reste inchangé et n’est pas une mesure de la console. L’assertion de taille/décalage ne valide que le layout candidat déjà utilisé, pas le contrat firmware.

La structure appelante reste intacte en cas d'erreur, notamment à la fermeture du descripteur temporaire. [Témoin statvfs](../toolchain/test-statvfs.cpp) étendu : succès partiel, valeur disponible omise, trois incohérences, erreur sans errno, plein/vide et arguments invalides ; ASan/UBSan hôte PASS, ancien runtime échoue au test négatif. Objets runtime Orbis D/R 8456/2792 octets, témoins liés 790 304/763 448 octets avec SDK 1813019 et objet candidat. ⚪ Aucune exécution matérielle ni modification de l’export actif.

## 🔎 Détection indépendante de la capacité

Pour chaque enfant direct de confiance, appeler séparément la fonction suivante.

```c
Ps4KitSlot slot = ps4_kit_volume_slot("/mnt", "/mnt/usb0", ps4_kit_directory_device);
```

- `PS4_KIT_SLOT_PRESENT` indique un dossier accessible dont le périphérique diffère de celui du parent. Vérifier la lecture séparément.
- `PS4_KIT_SLOT_ABSENT` indique uniquement ENOENT sur le chemin enfant après ouverture du parent. Le relevé n’est pas atomique et ne prouve aucune éjection physique.
- `PS4_KIT_SLOT_UNKNOWN` couvre un parent inaccessible, une erreur ou une identité identique. Consulter `slot.error` (zéro si identité identique). Continuer avec le chemin suivant.

La sonde utilise deux descripteurs successifs et ne consulte jamais la capacité. Si nécessaire, demander celle-ci à part avec `ps4_kit_volume_probe` et vérifier que le périphérique correspond toujours. Une erreur laisse la capacité inconnue.

## 📂 Relevé strict

1. Choisir les chemins absolus de confiance du consommateur. Pour le parcours USB, vérifier d’abord le parent /mnt puis les emplacements candidats /mnt/usb0 à /mnt/usb7. Ces huit noms sont une convention du premier consommateur, sans garantie du nombre de ports ni de la présence des répertoires.
2. Appeler `ps4_kit_volume_probe` sur le parent. En cas de succès (0), passer son champ device, les chemins, leur nombre, la fonction de mesure, un tampon distinct, sa capacité et le compteur à `ps4_kit_scan_volumes`. Les chemins sont empruntés. Une différence de périphérique avec le parent est un indice de montage, sans preuve du transport physique ni de l’identité persistante du support.
3. Ne publier le nouveau relevé que sur succès. Un chemin absent ou non répertoire est ignoré. Une mesure incomplète renvoie un errno positif et un compteur nul. Garder la liste précédente comme historique périmé. Ne jamais en déduire une éjection, un changement confirmé ou une capacité actuelle.
4. Utiliser available_bytes, calculé avec f_bavail et f_frsize après vérification des bornes. Zéro octet est distinct d’une erreur. Comparer à la taille prévue. La capacité ne réserve aucun octet et ne donne aucun droit d’écriture.
5. Sur erreur de lecture en cours, interrompre le lecteur et fermer son descripteur une fois. Refaire un relevé complet avant toute réouverture. Une reconnexion au même chemin peut correspondre à un autre support. Ne pas reprendre automatiquement un ancien décalage.

## 🔒 Ouverture relative et confinement

> [!WARNING]
> La couche de compatibilité `*at` du Kit ne constitue pas un mécanisme de confinement. Une application qui exige que chaque ouverture reste attachée atomiquement à un répertoire autorisé doit refuser l'opération tant qu'une primitive Orbis appropriée et sa sémantique ne sont pas attestées.

Le [runtime fichiers](../runtime/ps4_fileat.cpp) implémente `openat` et `fstatat` via les wrappers de [ps4_kit_app](../toolchain/application.cmake). La table associe le descripteur au nom du répertoire lors de son ouverture ; les composants sont normalisés lexicalement, puis un chemin absolu est transmis à `open`, `stat` ou `lstat`. `AT_SYMLINK_NOFOLLOW` sélectionne `lstat` sur ce chemin, et non une primitive native attachée à ce descripteur. Un changement de nom ou du chemin après ouverture du répertoire n'est pas protégé par ce contrat. Les opérations `realpath` et `readlink` sont elles aussi des adaptations : leur présence ne certifie pas une résolution physique complète.

Audit hors console le 28 décembre 2026 (export c9cef58, manifeste `3c7613403c28191cb3048b694ef16b672512e534385aa51474cf69486c1eeac9`) : le code documente les limites ENOSYS de la libc ; les exports dynamiques vérifiés de libkernel, libScePosix et libSceLibcInternal ne montrent pas `openat`, `fstatat` ni un équivalent `sceKernelOpenAt`. Libkernel expose notamment `lstat`, `sceKernelOpen` et `sceKernelFstat` ; libc.a possède des symboles `openat` et `fstatat` sans garantie native. Les constantes `O_NOFOLLOW`, `O_DIRECTORY` et `AT_SYMLINK_NOFOLLOW` présentes dans les en-têtes ne prouvent pas leur sémantique sur le matériel. L'hypothèse historique d'absence de liens ne suffit pas à garantir l'accès au répertoire initial, notamment pour une couche virtuelle ou un volume changeant.

Ne pas substituer une normalisation de chaîne, une séquence de stat/lstat, ou la vérification du fichier final à cette garantie. Les chemins physiques choisis et contrôlés par l'application sont un contrat différent de la résolution de noms non fiables fournis par un document/index externe. SQLite refuse déjà l'option explicite `SQLITE_OPEN_NOFOLLOW` de son VFS Orbis lorsque les parents ne peuvent pas être attestés ; voir [son contrat](sdk-llvm22.md). Aucun test réel, aucune API nouvelle et aucun contournement des permissions. La future qualification nécessite d'abord une primitive autorisée dont le contrat garantit une résolution relative confinée.

## 📂 Contrat actuel lstat / fstat

Le SDK expose lstat natif de libkernel et conserve l’alias lstat64. Le [témoin](../toolchain/test-native-lstat.py) vérifie la sémantique de l’alias sur hôte (lien symbolique et ENOENT) et la liaison Debug/Release de l’import natif. L’accès USB et le parcours de médias sont confirmés dans les candidats VLC récents ; Benjamin signale lstat fonctionnel et pense que fstat fonctionne aussi (01/01/2027). **⚪ À requalifier précisément** : fichier, répertoire, absence, lien synthétique, identité/type/taille de fstat et comparaison avec le fichier connu. Ne pas traiter les anciens refus comme des limitations définitives.

L’ancienne anomalie est documentée dans [#903](https://github.com/Nabouna32/PS4-Kit/issues/903). fstatat/openat et la résolution relative confinée constituent un contrat distinct ; aucune preuve supplémentaire n’est déduite des observations lstat/fstat.

## 🧪 Validation #215

Le [test](../toolchain/test-volumes.c) mesure un répertoire temporaire hôte et injecte des erreurs sur plusieurs emplacements. Les contrôles statvfs utilisent également un témoin du runtime. La correspondance avec les montages PS4 reste à établir.

- [ ] Après accord, utiliser un support autorisé avec un fichier témoin non sensible et un nom accentué. Relever uniquement compteurs, codes et tailles.
- [ ] Comparer capacité et disponibilité avec une référence. Ouvrir le témoin en lecture seule puis fermer. Retirer seulement après fermeture sûre.
- [ ] Reconnecter et vérifier absence de doublons et de données périmées. Garder les erreurs en cours de lecture en simulation, sans provoquer de retrait dangereux.

## 🔎 Disposition statfs et identité persistante (#1025)

Le volume détecté par le helper est une observation à un instant ; st_dev et le numéro du slot ne constituent pas une identité durable. Le f_fsid du type OpenOrbis est un scalaire alors que les sources FreeBSD 9 et 12 ont deux int32, et leurs tailles de noms diffèrent. La [sonde de disposition](../samples/statfs-layout-check/README.md) distingue ces hypothèses par deux lectures _fstatfs déjà utilisées, sur une racine effectivement montée et accessible, avec le tampon existant. Seulement la correspondance de disposition et la stabilité/non-nullité de l'identifiant sont rapportées, jamais la valeur brute. 12 cas hôte et liens D/R vérifiés, pas d'essai PS4. Aucun nouvel en-tête ABI ni helper d'identité exposé ; l'intégration MediaLibrary VLC #207 attend la preuve durable. Ne pas traiter la disposition candidate comme une structure firmware attestée.
