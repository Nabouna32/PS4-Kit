# 💾 Sonde USB V3

> Version : 3.0 | Dernière mise à jour : 2026-12-21 22:02 (Europe/Paris)

## 📌 Résumé
Sonde Debug KITD00260, version 01.02 de la sonde 260. Examine les deux séries de huit candidats du [relevé de volumes](../../docs/volumes.md) sans parcourir le contenu. Aucun montage, aucune écriture USB. Journal interne ajouté à chaque lancement dans `/data/ps4-kit/usb-264.log`.

## 🧪 Vérification
Depuis la racine, lancer `bash samples/usb-check/test.sh`. Pour le PKG, définir SDK (export LLVM 22), OPENORBIS (0.5.4), PKGTOOL et ajouter create-fself au PATH. Lancer `bash samples/usb-check/build.sh /chemin/absolu/neuf`. Valider le PKG avec pkg_validate.

Après accord, installer et lancer avec le disque déjà connecté. Attendre la sortie. Repérer le dernier BEGIN, les paires de lignes pour les témoins et les seize candidats et END. Aucun retrait en cours de test.

## 🔎 Interprétation
Comparer les témoins /, /data et /app0 aux chemins candidats /usb, /mnt, /mnt/usb0 à /mnt/usb7 (slot) et /usb0 à /usb7. Leurs noms ne garantissent pas leur existence. stat et open POSIX sont comparés à kstat et kopen natifs. Codes natifs en hexadécimal. Zéro indique un succès, close et kclose ne sont significatifs qu’après ouverture. distinct compare au parent et changed compare stat à fstat. −1 indique une mesure non exécutée ou une comparaison impossible.

Sur le même descripteur, fstat mesure l’identité, space le retour de fstatvfs et capacity la validité des compteurs. Les erreurs sont indépendantes. Lire MiB uniquement si capacity vaut zéro. Aucun format ni droit dans une autre application ne peut être déduit.

## 🔬 Module applicatif
Après la première série, relever sceSysmoduleIsLoaded pour UsbStorage et AutoMounterClient. Zéro confirme le chargement. Si UsbStorage renvoie une valeur non nulle et que le journal fonctionne, demander une fois sceSysmoduleLoadModule. Sur succès, refaire les mesures et libérer uniquement la référence acquise. Un échec est enregistré sans nouvelle tentative. Aucun chargement demandé pour AutoMounterClient. Les signatures incomplètes de UsbStorage.h ne sont pas utilisées. Aucun appel de mappage ou de transfert.
