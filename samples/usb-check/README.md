# 💾 Sonde USB 260

> Version : 1.0 | Dernière mise à jour : 2026-12-21 21:37 (Europe/Paris)

## 📌 Résumé
Sonde Debug autonome KITD00260. Examine le parent et les huit candidats du [relevé de volumes](../../docs/volumes.md) sans parcourir le contenu. Aucun montage, aucune écriture USB. Journal interne ajouté à chaque lancement dans `/data/ps4-kit/usb-260.log`.

## 🧪 Vérification
Depuis la racine, lancer `bash samples/usb-check/test.sh`. Pour le PKG, définir SDK (export LLVM 22), OPENORBIS (0.5.4), PKGTOOL et ajouter create-fself au PATH. Lancer `bash samples/usb-check/build.sh /chemin/absolu/neuf`. Valider le PKG avec pkg_validate.

Après accord, installer et lancer avec le disque déjà connecté. Attendre la sortie. Repérer le dernier BEGIN, les huit lignes et END. Aucun retrait en cours de test.

## 🔎 Interprétation
parent, stat, open et capacity indiquent zéro en cas de succès, sinon errno. close est significatif après ouverture réussie. distinct vaut 1 si le périphérique diffère du parent. changed compare deux mesures d’identité. −1 signifie comparaison impossible. MiB est significatif seulement si capacity vaut zéro. Une capacité indisponible ne prouve aucune absence. Ni le format ni l’accès depuis une autre application ne sont déduits.
