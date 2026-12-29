# 💾 Sonde USB V13

> Version : 13.1 | Dernière mise à jour : 2026-12-22 10:54 (Europe/Paris)

## 📌 Résumé
Sonde Debug KITD00260 01.12. Lecture seule sur les clés. Journal interne /data/ps4-kit/usb-291.log.

## 🧪 Vérification
Depuis la racine, lancer `bash samples/usb-check/test.sh`. Pour le PKG, définir SDK (export PS4 Kit qualifié), OPENORBIS (0.5.4 pour les ressources et outils du PKG, bibliothèques résolues dans SDK), PKGTOOL et ajouter create-fself au PATH. Lancer `bash samples/usb-check/build.sh /chemin/absolu/neuf`. Valider le PKG avec pkg_validate.

Après accord, installer et lancer avec le disque déjà connecté. Attendre la sortie. Repérer le dernier BEGIN, les paires de lignes pour les témoins et les seize candidats et END. Aucun retrait en cours de test.

## 🔎 Interprétation
Comparer les témoins /, /data et /app0 aux chemins candidats /usb, /mnt, /mnt/usb0 à /mnt/usb7 (slot) et /usb0 à /usb7. Leurs noms ne garantissent pas leur existence. stat et open POSIX sont comparés à kstat et kopen natifs. Codes natifs en hexadécimal. Zéro indique un succès, close et kclose ne sont significatifs qu’après ouverture. distinct compare au parent et changed compare stat à fstat. −1 indique une mesure non exécutée ou une comparaison impossible.

Sur le même descripteur, fstat mesure l’identité, space le retour de fstatvfs et capacity la validité des compteurs. Les erreurs sont indépendantes. Lire MiB uniquement si capacity vaut zéro. Aucun format ni droit dans une autre application ne peut être déduit.

## 🔬 Module applicatif
Après la première série, relever sceSysmoduleIsLoaded pour UsbStorage et AutoMounterClient. Zéro confirme le chargement. Si UsbStorage renvoie une valeur non nulle et que le journal fonctionne, demander une fois sceSysmoduleLoadModule. Sur succès, contrôler les exports puis libérer uniquement la référence acquise si la terminaison le permet. Un échec est enregistré sans nouvelle tentative. Aucun chargement demandé pour AutoMounterClient. Les signatures incomplètes de UsbStorage.h ne sont pas utilisées. La V13 compare deux portées de mappage.

## 🔍 Analyse Ghidra et V4 (#266)
Ghidra 12.1.4 en mode sans interface sur libSceUsbStorage.so OpenOrbis 0.5.4 (SHA-256 `3aee3935e4d03be81b30a1aac40eefd0aaa03d9f3210c287987a262f2213ba1c`). Les onze fonctions sceUsbStorage, dont Init, GetDeviceList, GetDeviceInfo et RequestMap, occupent chacune dix octets et terminent par un saut sur place. Cette bibliothèque de liaison ne permet pas de déduire les paramètres, tailles des structures ou conditions de montage. Ne jamais exécuter ces substituts.

La sonde cherche le module chargé par nom exact, avec ou sans suffixe .sprx, sur au plus 256 entrées. list, truncated, infoErrors et matches précisent les limites du relevé. Pour les symboles contrôlés, present=1 exige un retour nul et un pointeur non nul. Aucune adresse enregistrée. Une résolution réussie ne valide ni la signature ni les droits. Si le module est déjà chargé, la sonde contrôle ses exports sans le décharger.

Les structures de mesure sont initialisées à zéro. kchanged compare les identifiants natifs du chemin et du descripteur. pathDiff et fdDiff comparent les deux interfaces par chemin puis par descripteur. La valeur 1 observe un écart sans prouver un retrait. kfstat vaut ffffffff si l’ouverture native a échoué.

## 🔬 Comptage expérimental V6 (#270)
Les déclarations de [flatz](https://github.com/flatz/ps4_stub_lib_maker_v2/blob/a8d044c12ea2dc3fa190ce1769eeb48b30d28ed4/include/usb_storage.h) et un exemple applicatif PS4 (PSTools, révision e1cb56b, pluginLib.cpp lignes 101 à 104) concordent sur une initialisation avec attributs optionnels et une liste de valeurs 32 bits. La V5 reprend le pointeur nul et le compteur initialisé à zéro observés dans cet exemple. La limite du service et le sens exact du compteur restent à confirmer. Un résultat nul ne suffit pas à exclure les clés.

Exiger un module unique et les trois symboles de comptage. Après Init réussi, comparer les paires 0 puis 8 immédiatement, 8 puis 0 après deux secondes et 0 puis 8 quatre secondes plus tard. Le tableau réserve 256 entrées et un témoin supplémentaire. Ce témoin détecte une modification après appel sans garantir la protection contre tout dépassement. Retenir count uniquement si valid vaut 1. Aucun identifiant enregistré. Vérifier les chemins avant Term. Si Term échoue, laisser la fin du processus libérer le module. En cas d’arrêt inattendu, relever la dernière étape et ne pas relancer.

Aucun appel à RequestMap. Un nombre de périphériques ne donne ni format ni accès aux fichiers.

## 📋 Lecture des six mesures
step numérote les appels de 0 à 5. input est la valeur initiale du compteur et devices le code retour. Pour les premières count entrées, filled compte celles modifiées par rapport au témoin UINT32_MAX. La sonde rejette un compteur positif sans autant de cases renseignées, une valeur supérieure à la capacité explicite ou un témoin de fin altéré. Une sortie hors tableau ou un témoin altéré arrête la série. Aucune valeur individuelle ne figure dans le journal.

Un compteur nul en entrée et en sortie reste ambigu. Un écart répété selon input suggère un effet de la capacité, un changement entre deux paires suggère un effet du délai. Les appels successifs ne sont pas indépendants. Attendre la sortie de la sonde avant toute manipulation.

## 💾 Mesures V7 (#272)
Après le sixième appel, exiger une liste valide de 1 à 8 entrées distinctes. Si disponible, appeler sceUsbStorageGetDeviceInfo pour chaque identifiant de cette liste. index est un ordinal local sans correspondance présumée avec le port. Une erreur sur un support ne masque pas le suivant.

[flatz](https://github.com/flatz/ps4_stub_lib_maker_v2/blob/a8d044c12ea2dc3fa190ce1769eeb48b30d28ed4/include/usb_storage.h) et [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/usbd/usbstorage.cpp) concordent sur deux compteurs 64 bits en tête de structure. Hypothèse expérimentale en octets, convertis en Mio entiers. Comparer à une taille connue. Ne lire totalMiB et availableMiB que si valid=1. La zone de 4096 octets dépasse les deux structures publiées et le témoin ne garantit pas la sûreté de toute version. Effacer la réponse après extraction. Aucun numéro de série publié.

RequestMap reste exclu car les déclarations divergent sur le nombre de paramètres et les droits en lecture seule restent inconnus. La vérification des chemins mesure seulement leur visibilité applicative.

## 📂 Lecture expérimentale V8 (#274)
Les modèles de [shadPS4](https://github.com/shadps4-emu/shadPS4/blob/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/usbd/usbstorage.cpp#L391) et [PS4Recomp](https://github.com/wie-project/PS4Recomp/blob/d0f891f49a6ecacb540510b0ad6209d707784a95/pkg/runtime/modules/libSceUsbStorage/ps4_usb_storage.h) suggèrent trois appels Getdents et un en-tête de huit octets. La convention reste à vérifier sur matériel. Exiger les trois symboles du même fournisseur et une capacité cohérente. Ne pas confondre une résolution impossible avec un répertoire vide.

Par volume, au maximum 16 lectures de 64 Kio. Refuser les tailles incohérentes, vérifier la terminaison des noms et fermer chaque descripteur valide une seule fois. La lecture se limite à la racine. Aucune récursion ni ouverture de fichier. Seuls les compteurs sont conservés. Une extension reconnue ne garantit ni le contenu ni sa lecture.

Exiger result=end et close=00000000 pour interpréter le relevé complet. limit signale une troncature, format une entrée incompatible. Les catégories pkg et video concernent uniquement les entrées de type fichier régulier. other regroupe les types inconnus ou différents. En cas de fermeture en erreur ou de témoin altéré, arrêter les inspections et relever le dernier marqueur.

## 🔎 Liaison auxiliaire V10 (#279)

La V9 (#276) ne voyait aucun module auxiliaire séparé et ne résolvait pas les trois noms sur le module principal. [create-fself](https://github.com/OpenOrbis/create-fself/blob/f2da6229684ce320f673c06fceac9c218f621788/pkg/oelf/OELFStrangeLibs.go#L112) associe la bibliothèque libSceUsbStorageAux au module libSceUsbStorage. La V10 importe directement le trio depuis OpenOrbis 0.5.4. Le trio conserve les signatures expérimentales du modèle V8. Aucune modification du SDK exporté.

Le contrôle de construction compare les trois identifiants du modèle shadPS4 cité plus haut et exige le même couple bibliothèque/module dans le fichier Orbis. Le chargeur peut refuser le paquet avant BEGIN. Dans ce cas relever le message, sans relancer. Un inventaire avec aux=0 reste compatible avec la liaison. directory=linked-aux indique le mode choisi, sans garantir que le premier appel réussisse.

Relever dirOpen, result, close, pkg et video par index. Les sous-dossiers ne sont pas parcourus.

## 🧪 V12 — portée du mappage (#288)

La V11 a renvoyé 0x80F40014 sur la racine avant toute opération de fichier. La V12 conserve les paramètres expérimentaux issus du modèle shadPS4 cité en V8. Deux inventaires complets et une seule entrée vidéo sont exigés. La capacité ne sert plus à identifier le support.

Comparer scope=root et scope=child du même index. La sonde demande la racine puis le premier dossier admissible, avec les options à zéro. Elle exclut les noms cachés, les dossiers système courants et les chemins ambigus. Si la clé vidéo ne présente aucun dossier admissible, elle signale ce manque et effectue la comparaison sur la seconde clé si possible. Aucun nom collecté. La sonde ouvre seulement les chemins USB reconnus. Elle lit au plus 4096 octets de la vidéo si sa racine est accessible. Aucune création ni suppression USB.

Un refus de mappage est une mesure. Un succès impose une libération sur la même requête. Toute anomalie de garde, de lecture ou de libération arrête la comparaison. Contrôler map, accepted, directory-open, videoBytes, unmap et END. Un code identique ne suffit pas à en déduire la cause.

## 🔎 V13 — comparaison des deux supports (#291)

Après deux inventaires complets et une vidéo unique, la sonde traite chaque support dans l’ordre du relevé. Elle demande sa racine puis le premier dossier admissible, si disponible. Les deux appels conservent les mêmes options. Aucun nom ni contenu enregistré. La sonde lit au plus 4 Kio de vidéo si sa racine est accessible. Aucune écriture USB.

Les indicateurs pathChanged et featuresChanged comparent les sorties à des témoins, sans interpréter leur contenu. terminated signale un octet nul dans le tampon, guard contrôle les deux limites. Un refus ne donne jamais lieu à une ouverture de chemin. comparison=complete signale la fin de la série, pas le succès du mappage. Contrôler ensuite term, unload si nécessaire et END.
