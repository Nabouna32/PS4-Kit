# 💾 Sonde de disposition statfs

> Version : 1.0 | Dernière mise à jour : 2027-01-01 22:22 (Europe/Paris)

## 📌 Résumé

Le runtime Kit utilise déjà _fstatfs(fd, void*) avec un tampon de 2 344 octets et vérifie le préfixe de 72 octets connu. La sonde cherche des indices du reste de la disposition sans définir une nouvelle ABI. Elle observe uniquement des racines de clés montées et déjà accessibles par l'application.

## 🔎 Hypothèses vérifiées

- [FreeBSD 9.0, sys/sys/mount.h](https://github.com/freebsd/freebsd-src/blob/0d9d75b124880ee5a3aeb5c2af92a04340c02bef/sys/sys/mount.h) : SHA-256 af1c6f1b2359818f6465ec9f675eb04480376ebb454524bf90fbfd912c0eb153, fsid_t deux int32, noms 88 octets.
- [FreeBSD 12.0, sys/sys/mount.h](https://github.com/freebsd/freebsd-src/blob/12b769ed36a115da3b5013c92cdf294a3a5de98d/sys/sys/mount.h) : SHA-256 905ae67368495ea5b343f229a754b5343bf46320432a99b445e0352d8eeafab9, fsid_t deux int32, noms 1 024 octets.
- L'en-tête fourni OpenOrbis 0.5.4 bits/statfs.h déclare un f_fsid scalaire uint32 et MNAMELEN 1024. La différence décale les champs texte de quatre octets. Aucun changement de cet en-tête dans cette PR.

| masque | position type | position racine montée | largeur fsid envisagée |
|---|---:|---:|---:|
| 1 — FreeBSD 9 | 280 | 384 | 8 |
| 2 — FreeBSD 12 | 280 | 1320 | 8 |
| 4 — OpenOrbis scalaire | 276 | 1316 | 4 |

Ces décalages sont calculés des déclarations sources, **pas** des preuves PS4. Aucune copie de code tiers ni interprétation des champs privés.

## 🧪 Qualification

- Hôte : 12 cas de classification synthétiques, ASan/UBSan et CTest 1/1 : trois dispositions, ambiguïté, champ absent/zéro, garde, préfixe ou chaînes invalides.
- Orbis : compilations/liens Debug et Release avec SDK cd56bdd (manifeste 103b60899c178625d75018acd5afee08c8178e8f9ae3a5995a5bcb2cd4f18ca6), LLVM 23.1.8 et BUILD_ID a7b4ab77eb697e3a (SHA-256 tronqué du source, CMakeLists.txt et manifeste). Debug 835 608 octets SHA-256 e4380bf47be80b62379f84871b034688bd2c3f6a9f53e275510a3149140830ed ; Release 807 936 octets SHA-256 d13dba51860851614bfe1e104c2eb987325ec95d29d3cf4f212cd3e9496742c4. Import _fstatfs dans les deux, sceKernelDebugOutText en Debug. Aucun ELF exécuté sur console, aucun PKG généré.

## 🎮 Procédure future (sur demande)

1. Laisser une clé USB montée sur la console. Lancer uniquement la sonde Debug attribuée, avec klog armé au préalable ; ne pas débrancher pendant cette première observation.
2. Examiner les lignes STATFS LAYOUT BEGIN, STATFS SLOT et END. Le parent /mnt et les slots usb0 à usb7 sont les mêmes chemins ordinaires que le helper de volumes.
3. Une absence de chemin ENOENT est rapportée ABSENT_PATH ; MOUNT_UNCONFIRMED n'est pas une preuve d'absence. Une racine n'est sondée que si l'identité de son descripteur diffère de celle du parent. Deux appels bornés sur le même descripteur, sentinelles différentes après le préfixe, gardes vérifiées et identité du descripteur revérifiée.
4. Si les deux appels réussissent, prefix=1 signifie que les champs connus sont cohérents. mask est la somme des dispositions candidates dont un type terminé et la racine attendue correspondent dans les deux réponses. mask=0 est non concluant ; mask multiple est ambigu. Une disposition unique permet seulement d'observer id_written_equal et id_nonzero, sans publier un identifiant. Même deux valeurs égales et non nulles dans **cette session** ne prouvent ni permanence après débranchement ni unicité entre deux clés.
5. Arrêter si guards=0, CLOSE_ERROR ou END STOP ; ne pas répéter en boucle. Si aucune disposition ne correspond, laisser l'ABI non déterminée.

Aucun accès au contenu d'un fichier, identifiant brut, nom de périphérique, propriétaire, modification de privilège, montage/démontage ni écriture. Un test futur de réinsertion et de clés distinctes devra être autorisé séparément avant d'exposer une identité persistante pour la médiathèque. Voir [volumes](../../docs/volumes.md).
