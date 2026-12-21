# 💾 Sonde USB V2

> Version : 2.0 | Dernière mise à jour : 2026-12-21 21:56 (Europe/Paris)

## 📌 Résumé
Sonde Debug KITD00260, version 01.01 de la sonde 260. Examine le parent et les huit candidats du [relevé de volumes](../../docs/volumes.md) sans parcourir le contenu. Aucun montage, aucune écriture USB. Journal interne ajouté à chaque lancement dans `/data/ps4-kit/usb-262.log`.

## 🧪 Vérification
Depuis la racine, lancer `bash samples/usb-check/test.sh`. Pour le PKG, définir SDK (export LLVM 22), OPENORBIS (0.5.4), PKGTOOL et ajouter create-fself au PATH. Lancer `bash samples/usb-check/build.sh /chemin/absolu/neuf`. Valider le PKG avec pkg_validate.

Après accord, installer et lancer avec le disque déjà connecté. Attendre la sortie. Repérer le dernier BEGIN, les paires de lignes pour les témoins et les huit emplacements et END. Aucun retrait en cours de test.

## 🔎 Interprétation
stat, open et capacity indiquent zéro en cas de succès, sinon errno. close est significatif après ouverture réussie. distinct vaut 1 si le périphérique diffère du parent. changed compare deux mesures d’identité. −1 signifie comparaison impossible. MiB est significatif seulement si capacity vaut zéro. Une capacité indisponible ne prouve aucune absence. Ni le format ni l’accès depuis une autre application ne sont déduits.

## 🔬 Comparaison V2
Les témoins /, /data et /app0 précèdent /mnt et les huit chemins /mnt/usb0 à /mnt/usb7. Comparer stat et open POSIX à kstat et kopen natifs, avec les mêmes options. Les codes natifs sont hexadécimaux, zéro indique le succès. kclose est significatif après ouverture réussie. Chaque méthode compare le périphérique à son propre relevé de /mnt.

UsbStorage indique le retour brut de sceSysmoduleIsLoaded. Zéro confirme le chargement du module, sans prouver que les périphériques sont accessibles. Aucun chargement demandé. Les signatures incomplètes de UsbStorage.h ne sont pas utilisées. Une absence commune aux deux méthodes ne permet pas de trancher entre chemin, montage et visibilité applicative.
