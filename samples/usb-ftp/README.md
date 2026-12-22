# 💾 USB V14 — lecture locale par FTP

> Version : 1.0 | Dernière mise à jour : 2026-12-22 21:57 (Europe/Paris)

La sonde utilise le serveur FTP GoldHEN déjà activé sur la console. Elle ne modifie aucun fichier USB. Le seul journal applicatif est /data/ps4-kit/usb-308.log. Les noms et les octets lus restent en mémoire.

## 🧪 Essai

Conserver le FTP actif et une unique vidéo à la racine des supports. Installer KITD00260 version 01.13 puis lancer la sonde. Elle se ferme seule. La version PS4 utilise uniquement 127.0.0.1 sur le port 2121. La version hôte prend PS4_IP dans son environnement privé.

Les huit dossiers candidats sont inventoriés par NLST. Leur existence ne prouve pas la présence de huit supports. Pour une vidéo unique, la sonde demande la taille, lit les 256 derniers octets, recule et lit les 512 derniers. Les deux transferts doivent se terminer normalement et leurs 256 octets communs doivent correspondre. Les indicateurs overlap=1 et end=1 valident cette séquence.

## 🔧 Construction

Définir SDK, OPENORBIS et PKGTOOL selon le guide du Kit, placer create-fself dans PATH et lancer `bash samples/usb-ftp/build.sh /chemin/absolu/neuf`. Valider le PKG avant transfert.

## ⚠️ Limites

Ce test vérifie la boucle locale avec un service FTP actif. Il ne valide ni le montage natif, ni la lecture continue, ni la navigation récursive dans une application. Le client de diagnostic utilise des listes de 64 Kio maximum et refuse plusieurs vidéos. Ne pas exposer le service sur Internet.
