# 💾 Sonde USB V5

> Version : 5.0 | Dernière mise à jour : 2026-12-21 22:23 (Europe/Paris)

## 📌 Résumé
Sonde Debug KITD00260, version 01.04 de la sonde 260. Examine les deux séries de huit candidats du [relevé de volumes](../../docs/volumes.md) sans parcourir le contenu. Aucun montage, aucune écriture USB. Journal interne ajouté à chaque lancement dans `/data/ps4-kit/usb-268.log`.

## 🧪 Vérification
Depuis la racine, lancer `bash samples/usb-check/test.sh`. Pour le PKG, définir SDK (export LLVM 22), OPENORBIS (0.5.4), PKGTOOL et ajouter create-fself au PATH. Lancer `bash samples/usb-check/build.sh /chemin/absolu/neuf`. Valider le PKG avec pkg_validate.

Après accord, installer et lancer avec le disque déjà connecté. Attendre la sortie. Repérer le dernier BEGIN, les paires de lignes pour les témoins et les seize candidats et END. Aucun retrait en cours de test.

## 🔎 Interprétation
Comparer les témoins /, /data et /app0 aux chemins candidats /usb, /mnt, /mnt/usb0 à /mnt/usb7 (slot) et /usb0 à /usb7. Leurs noms ne garantissent pas leur existence. stat et open POSIX sont comparés à kstat et kopen natifs. Codes natifs en hexadécimal. Zéro indique un succès, close et kclose ne sont significatifs qu’après ouverture. distinct compare au parent et changed compare stat à fstat. −1 indique une mesure non exécutée ou une comparaison impossible.

Sur le même descripteur, fstat mesure l’identité, space le retour de fstatvfs et capacity la validité des compteurs. Les erreurs sont indépendantes. Lire MiB uniquement si capacity vaut zéro. Aucun format ni droit dans une autre application ne peut être déduit.

## 🔬 Module applicatif
Après la première série, relever sceSysmoduleIsLoaded pour UsbStorage et AutoMounterClient. Zéro confirme le chargement. Si UsbStorage renvoie une valeur non nulle et que le journal fonctionne, demander une fois sceSysmoduleLoadModule. Sur succès, contrôler les exports puis libérer uniquement la référence acquise si la terminaison le permet. Un échec est enregistré sans nouvelle tentative. Aucun chargement demandé pour AutoMounterClient. Les signatures incomplètes de UsbStorage.h ne sont pas utilisées. Aucun appel de mappage ou de transfert.

## 🔍 Analyse Ghidra et V4 (#266)
Ghidra 12.1.4 en mode sans interface sur libSceUsbStorage.so OpenOrbis 0.5.4 (SHA-256 `3aee3935e4d03be81b30a1aac40eefd0aaa03d9f3210c287987a262f2213ba1c`). Les onze fonctions sceUsbStorage, dont Init, GetDeviceList, GetDeviceInfo et RequestMap, occupent chacune dix octets et terminent par un saut sur place. Cette bibliothèque de liaison ne permet pas de déduire les paramètres, tailles des structures ou conditions de montage. Ne jamais exécuter ces substituts.

La sonde cherche le module chargé par nom exact, avec ou sans suffixe .sprx, sur au plus 256 entrées. list, truncated, infoErrors et matches précisent les limites du relevé. Pour les trois symboles de la V5, present=1 exige un retour nul et un pointeur non nul. Aucune adresse enregistrée. Une résolution réussie ne valide ni la signature ni les droits. Si le module est déjà chargé, la sonde contrôle ses exports sans le décharger.

Les structures de mesure sont initialisées à zéro. kchanged compare les identifiants natifs du chemin et du descripteur. pathDiff et fdDiff comparent les deux interfaces par chemin puis par descripteur. La valeur 1 observe un écart sans prouver un retrait. kfstat vaut ffffffff si l’ouverture native a échoué.

## 🔬 Comptage expérimental V5 (#268)
Les déclarations de [flatz](https://github.com/flatz/ps4_stub_lib_maker_v2/blob/a8d044c12ea2dc3fa190ce1769eeb48b30d28ed4/include/usb_storage.h) et un exemple applicatif PS4 (PSTools, révision e1cb56b, pluginLib.cpp lignes 101 à 104) concordent sur une initialisation avec attributs optionnels et une liste de valeurs 32 bits. Le test reprend le pointeur nul et le compteur initialisé à zéro observés dans cet exemple. La limite du service et le sens exact du compteur restent à confirmer. Un résultat nul ne suffit pas à exclure les clés.

Exiger un module unique et les trois symboles. Après Init réussi, attendre deux secondes et demander une seule liste. Le tableau réserve 256 entrées et un témoin supplémentaire. Ce témoin détecte une modification après appel sans garantir la protection contre tout dépassement. Retenir count uniquement si valid vaut 1. Aucun identifiant enregistré. Vérifier les chemins avant Term. Si Term échoue, laisser la fin du processus libérer le module. En cas d’arrêt inattendu, relever la dernière étape et ne pas relancer.

Aucun appel à GetDeviceInfo ou RequestMap. Un nombre de périphériques ne donne ni format ni accès aux fichiers.
