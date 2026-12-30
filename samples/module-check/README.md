# 🧩 Bibliothèque C de laboratoire Orbis

> Version : 1.0 | Dernière mise à jour : 2026-12-30 21:58 (Europe/Paris)

Recette expérimentale #746 pour [#573](https://github.com/Nabouna32/PS4-Kit/issues/573). Aucun changement du pilote applicatif, de libdl ou de l’export actif.

## 🔬 Ce que la comparaison établit

- 🔴 [#616](https://github.com/Nabouna32/PS4-Kit/issues/616) version 01.01, retour de chargement 0x80020016 avant résolution. ELF historique reproduit à l’octet sur LLVM 23.1.8 (SHA-256 `159ef47f1ac9320b21d0319883f6edcfef591fca724998e0f1cbdd26ff4c3bc7`). Deux GNU_RELRO, dont un vide. L’OELF conservé présente deux SCE_RELRO et les PT_LOAD 3 et 4 superposés. Le [convertisseur](https://github.com/OpenOrbis/create-fself/blob/f2da6229684ce320f673c06fceac9c218f621788/pkg/oelf/OELFGenProgramHeaders.go) sélectionne un intervalle pour traiter les LOAD et convertit chaque RELRO.
- 🟢 Matrice locale à objets constants. La clause TLS du lien applicatif avec alignement et avancée du compteur crée une section intermédiaire entre .dynamic et .got même sans variable TLS. Deux GNU_RELRO en PIE et shared. Avec la clause OpenOrbis non rembourrée, un seul dans les deux modes. Voir les [règles LLD](https://lld.llvm.org/ELF/linker_script.html). Ceci isole le défaut de disposition. Le motif interne du refus console reste inconnu.
- 🟡 [#618](../libok-net-probe/README.md) normal 01.02, succès historique de la séquence complète depuis /app0. Différences simultanées de mode, entrée, dépendances, CRT et relocalisations. Le CRT brut définit les bornes comme objets en BSS, avec deux GLOB_DAT. La recette ici déclare les bornes externes et les définit au lien. CRT en O0 car O2 a produit une relocalisation RELATIVE hors profil.
- 🔴 Le refus EACCES documenté sur /data concernait une conversion distincte du même ELF, sous un autre nom après copie. La sonde poursuivait même si la copie échouait. Aucun contrat public identifié pour du code téléchargé. Ne pas extrapoler à tout stockage ou réessayer en contexte privilégié.

## 🧪 Reproduction

Exporter SDK (export actif), LLVM (bin de 23.1.8), OPENORBIS (racine de la distribution 0.5.4). Sources [CRT et script OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/tree/b458dfd9d2f5c40aa249b127c9b9b4488afdc686), conservées localement avec leurs licences. Trois empreintes contrôlées avant génération. Pour un autre module C, préciser MODULE_INCLUDE absolu si nécessaire et énumérer les fonctions publiques après le nom de bibliothèque.

```sh
bash samples/module-check/test.sh
bash samples/module-check/build.sh /tmp/kit-module-neuf samples/module-check/probe.c libKitProbe ps4kit_module_probe
```

🟢 SDK 368109b, deux constructions identiques, SHA-256 du PRX `963b037fdcd2e6ded4eb362cf4750738613508c12778151cd5f38fea24b772fd`. Quatre mutations refusées. Contrôles de disposition, paramètre, dépendance libkernel.prx et exports via DT_SCE_SYMTAB et DT_SCE_STRTAB. Les noms affichés par readelf pour NEEDED dans l’OELF peuvent pointer dans la table ELF d’origine. Le contrôle utilise les tables natives et les [identifiants OpenOrbis](https://github.com/OpenOrbis/create-fself/blob/f2da6229684ce320f673c06fceac9c218f621788/pkg/oelf/OELFGenDynlibData.go).

## 🎮 Limites et scénario

⚪ Utiliser uniquement les sorties d’une commande réussie dans un PKG de test privé. Résoudre ps4kit_module_probe depuis /app0/sce_module/libKitProbe.prx selon [using_library](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/b458dfd9d2f5c40aa249b127c9b9b4488afdc686/samples/using_library/using_library/main.cpp), attendre 0x373f373f pour 0x2468ace0, arrêter après retour et libérer le module. Conserver les codes de chaque étape. Pas d’exécution réelle de ce candidat.

Recette limitée à nos sources de confiance sans allocation partagée, initialiseur, TLS, exception ni relocalisation dynamique. Aucun validateur de sécurité pour fichiers téléchargés. Une bibliothèque C++ aurait notamment besoin d’un contrat de destructeurs et de durée de vie du runtime (#33). Un échec de chargement doit remonter directement à l’application.
