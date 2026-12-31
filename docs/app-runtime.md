# 📦 Modules runtime du paquet Orbis standard

> Version : 1.0 | Dernière mise à jour : 2026-12-31 14:06 (Europe/Paris)

Un ELF lié et un PKG extrait ne prouvent pas qu’un processus console peut démarrer. Sur VLC 01.00 (VLCP03024), le klog a signalé `/app0/sce_module/libSceFios2.prx` manquant, code 0x80020002 et terminaison 0xa0020102, avant l’interface.

Le stage d’un candidat **privé standard** doit contenir les deux entrées runtime contrôlées `sce_module/libSceFios2.prx` et `sce_module/libc.prx`. Le verrou retient uniquement les empreintes des fichiers locaux exacts déjà utilisés par les candidats Kodi. Aucun binaire n’est conservé dans le dépôt ni dans l’export MIT ; aucun téléchargement ni droit de redistribution publique implicite.

## 🧪 Vérification

Depuis le Kit, avec le chemin absolu du stage et de l’archive locale qualifiée :

```sh
python3 scripts/stage-app-runtime.py --private-lab --stage /chemin/stage --archive /chemin/openorbis-0.5.4.tar.gz
python3 scripts/stage-app-runtime.py --private-lab --stage /chemin/stage
```

Le script refuse un module manquant, modifié ou redirigé et ne remplace jamais un fichier différent. L’appel sans archive vérifie seulement le stage. Le générateur du PKG doit comparer les empreintes des deux entrées après extraction ; aucun résultat matériel n’est déduit. Les profils spécialisés et la redistribution publique nécessitent une qualification distincte.

Tests hôte des refus sur fichiers synthétiques : `python3 -B scripts/test_app_runtime.py -v`.
