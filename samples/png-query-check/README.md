# 🖼️ Sonde PNG : taille de travail native

> Version : 1.0 | Dernière mise à jour : 2027-01-01 20:44 (Europe/Paris)

## 📌 Résumé

Un seul appel public à scePngEncQueryMemorySize, avec la déclaration existante à un paramètre dans OpenOrbis. Le prototype et les 16 octets du paramètre sont vérifiés à la compilation. Le retour est rapporté, pas interprété comme une allocation qualifiée.

Aucun accès aux fichiers, glyphes ou ressources système, aucune image créée, aucune modification de protection. La sonde charge uniquement le module PNG encode public s'il n'est pas déjà chargé et libère seulement sa propre référence.

## 🧪 Qualification

- Hôte : sept classifications (positif, zéro, négatif, champs modifiés).
- Orbis : compilations/liens Debug et Release, Kit 9ea67bd, BUILD_ID 43a4b7410232e649 (SHA-256 tronqué de main.c, CMakeLists.txt et manifeste), LLVM 23.1.8. Debug 836 120 octets, SHA-256 d3d2a73abf2b8fa4f83fe6d752f6b735a909bdd0921a0548790239e6ba96731f ; Release 808 088 octets, SHA-256 28807452fc72ae4b413b2c8c6fdf7bca0a23e8fdb9523340a25d56b40e35322b. Seul l'appel PNG QueryMemorySize est importé, avec les fonctions Sysmodule nécessaires. Debug importe sceKernelDebugOutText ; Release utilise le wrapper de journalisation existant __wrap_sceKernelDebugOutText sans import natif. Aucun PKG.
- ⚪ Console : uniquement si le propriétaire demande un essai réel.

## 🎮 Procédure future

Capturer klog avant de lancer uniquement la version Debug attribuée à son build (Release ne transmet pas ces journaux). Relever les lignes PNG QUERY BEGIN, MODULE, CALL, RETURN et END. Ne pas répéter en boucle si un échec ou une absence de END survient.

- REPORTED_ONLY : retour positif et paramètre intact ; conserver sa valeur brute, sans déduire une taille universelle.
- REJECTED : retour nul/négatif, même si les champs restent intacts.
- INPUT_CHANGED : arrêter cette qualification et analyser les traces depuis le poste.
- MODULE_UNAVAILABLE : aucun appel de requête ; résultat non qualifié.
- clean=0 : échec de libération, ne pas annoncer un cycle de vie réussi.

La requête est limitée au contrat connu PngEnc. Les signatures QueryMemorySize de PngDec/JpegDec/JpegEnc restent à établir ; aucun appel de ces fonctions n'est effectué. Voir le [registre images](../../docs/images.md).
