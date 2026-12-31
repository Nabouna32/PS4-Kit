# 📦 Modules runtime du paquet Orbis standard

> Version : 1.1 | Dernière mise à jour : 2026-12-31 19:35 (Europe/Paris)

Un ELF lié et un PKG extrait ne prouvent pas qu’un processus console peut démarrer. Sur VLC 01.00 (VLCP03024), le klog a signalé `/app0/sce_module/libSceFios2.prx` manquant, code 0x80020002 et terminaison 0xa0020102, avant l’interface.

Le stage d’un candidat **privé standard** doit contenir les deux entrées runtime contrôlées `sce_module/libSceFios2.prx` et `sce_module/libc.prx`. Le verrou retient uniquement les empreintes des fichiers locaux exacts déjà utilisés par les candidats Kodi. Aucun binaire n’est conservé dans le dépôt ni dans l’export MIT ; aucun téléchargement ni droit de redistribution publique implicite.

## 🔧 Contrat commun de packaging (#924)

Compiler ou lier un ELF avec le SDK ne crée pas les fichiers du paquet. Pour toute application compilée avec PS4 Kit, le parcours de packaging commun doit vérifier le stage **et** son manifeste GP4 avant le dernier générateur. Le même contrôle s'applique dans make-pkg.sh aux styles SFO plain, retroarch et keep, indépendamment du nom du projet. Les ressources déjà préparées par le parcours existant sont conservées seulement si conformes au verrou ; le contrôle n'écrase aucun module ni n'en télécharge. Un stage incomplet ou incompatible est refusé avec un diagnostic précis au lieu de produire un paquet connu incomplet.

- La commande commune de vérification est `ps4-kit package-check` ; elle est strictement en lecture seule.
- Le futur export SDK inclut le même outil hôte relocalisable et son verrou, sans module runtime propriétaire. Son intégration dans l'export actif reste soumise à la qualification habituelle.
- Un consommateur qui génère lui-même son GP4 doit appeler le même contrôle avant son générateur, et vérifier les empreintes des fichiers réellement extraits de son paquet. Le SDK ne peut pas intercepter un outil de packaging arbitraire utilisé directement.
- Les paquets externes déjà produits avec un autre runtime ne constituent pas une application compilée avec le SDK. Il n'y a pas d'exception par nom d'application ni de bascule cachée de validation dans le packager commun.

> [!NOTE]
> Le contrôle n'est pas une installation de modules et n'établit aucun droit de redistribution. Une source locale qualifiée et autorisée reste nécessaire au stage privé. Aucun changement de code de démarrage, privilèges, ABI ou modules système du SDK n'est nécessaire à cette vérification.

## 🧪 Vérification

Depuis le Kit, avec le chemin absolu du stage et de l’archive locale qualifiée :

```sh
python3 scripts/stage-app-runtime.py --private-lab --stage /chemin/stage --archive /chemin/openorbis-0.5.4.tar.gz
python3 scripts/stage-app-runtime.py --private-lab --stage /chemin/stage
```

Le script refuse un module manquant, modifié ou redirigé et ne remplace jamais un fichier différent. L’appel sans archive vérifie seulement le stage. Le générateur du PKG doit comparer les empreintes des deux entrées après extraction ; aucun résultat matériel n’est déduit. Les profils spécialisés et la redistribution publique nécessitent une qualification distincte.

Tests hôte des refus sur fichiers synthétiques : `python3 -B scripts/test_app_runtime.py -v`.

Le contrôle commun lit également le manifeste GP4 lorsque fourni et exige les deux chemins cibles exacts, une entrée par module et la source correspondant au stage vérifié. Tests synthétiques : module manquant, différent, dossier redirigé, verrou incomplet, manifeste incomplet/ambigu ou source incorrecte ; le générateur réel n'est jamais exécuté par ces tests. Le test du parcours commun utilise un simulateur qui refuse toujours de créer un PKG. Le test d'un contrôleur relocalisé confirme une lecture seule. Aucune qualification de lancement réel n'est déduite.
