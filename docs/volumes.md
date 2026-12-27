# 💾 Volumes visibles et capacité disponible

> Version : 1.1 | Dernière mise à jour : 2026-12-27 12:00 (Europe/Paris)

## 📌 Résumé

`<ps4-kit/volumes.h>` examine en lecture seule les répertoires fournis par une application. Il ne monte, ne démonte et n’éjecte rien. Aucune dépendance à libusb. L’ouverture d’un répertoire ne garantit ni l’accès à tous ses fichiers ni le droit d’écriture.

## 🔧 Liaison

Après `find_package(PS4Kit CONFIG REQUIRED)`, lier `PS4Kit::Volumes` ou placer `-lps4kit-volumes` après les objets via les pilotes du kit. La bibliothèque facultative utilise le fournisseur fstatvfs du runtime sur un descripteur déjà ouvert. Aucun remplacement global de statvfs. Conserver un seul fournisseur en cas de runtime reconstruit localement.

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

## 🧪 Validation #215

Le [test](../toolchain/test-volumes.c) mesure un répertoire temporaire hôte et injecte des erreurs sur plusieurs emplacements. Les contrôles statvfs utilisent également un témoin du runtime. La correspondance avec les montages PS4 reste à établir.

- [ ] Après accord, utiliser un support autorisé avec un fichier témoin non sensible et un nom accentué. Relever uniquement compteurs, codes et tailles.
- [ ] Comparer capacité et disponibilité avec une référence. Ouvrir le témoin en lecture seule puis fermer. Retirer seulement après fermeture sûre.
- [ ] Reconnecter et vérifier absence de doublons et de données périmées. Garder les erreurs en cours de lecture en simulation, sans provoquer de retrait dangereux.
