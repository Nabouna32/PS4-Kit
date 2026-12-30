# 🧪 Sonde de module applicatif empaqueté

> Version : 0.5 | Dernière mise à jour : 2026-12-30 02:35 (Europe/Paris)

## 📌 Objectif
Première étape de #573 / #616 : vérifier un module original faisant uniquement un calcul, installé **dans le propre PKG de cette sonde**. Aucun chargement de fichier téléchargé, aucune opération privilégiée, aucun contournement de protections. Le chargement depuis une extension Kodi installée reste une autre qualification.

Le consommateur utilise l'interface déclarée dans libkernel, un chemin fixe dans le PKG, un symbole C et un résultat attendu. Le module original est compilé comme objet par le pilote Kit. La construction de référence ci-dessous produit un PRX empaqueté séparé, sans prétendre que le mode module du Kit est déjà disponible.

## 🔧 Compilation et obstacles
Export SDK 1813019 et LLVM 23.1.8 : compilation du consommateur et de l'objet via CMake/Ninja Debug réussies (3 étapes, ELF 785288 octets, SHA-256 `7e78b7a88cefa19b6bdb90b5465337fd2432b98e1c94f16d96cebd0e3592e84c`).

Le pilote SDK refuse le mode bibliothèque partagée, et son ancre de mode exige `ps4_kit_debug_runtime`. Le CRT de bibliothèque n'est pas exporté. Comparaison avec [le CRT public OpenOrbis v0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/b458dfd9d2f5c40aa249b127c9b9b4488afdc686/src/crt/crtlib.c), SHA-256 `f61b856cb9ec85c740e9b57acb3b5a39a1713aa61caee9444d9fb8c38e4e01bb` : compilation de l'objet CRT réussie, liaison de bibliothèque refusée pour symbole de runtime Kit non défini. Aucune conversion PRX ni PKG produite par ce mode Kit. Ne pas remplacer l'ancre par un faux symbole ou neutraliser un contrôle. Il faut un mode de construction et un runtime de module explicitement qualifiés, distincts du runtime de l'exécutable.

Référence d'usage normal : [OpenOrbis using_library](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/v0.5.4/samples/using_library/README.md).

## 🔬 Référence indépendante du mode application Kit

Avec LLVM 23.1.8 et le CRT public épinglé, le parcours de bibliothèque OpenOrbis a été évalué séparément, **sans changer le pilote ou le runtime Kit**. Corrections de liaison de référence : déclarer les bornes du tableau d'initialisation comme externes, les définir dans le script de liaison de module, exporter la fonction C de sonde. L'objectif est uniquement l'ABI d'un module original sans état ni initialiseur. La compilation du module n'utilise pas le mode application Kit ; elle ne qualifie donc ni les bibliothèques Kit dans un module ni un chargeur à la demande.

- ELF de référence : `159ef47f1ac9320b21d0319883f6edcfef591fca724998e0f1cbdd26ff4c3bc7`.
- OELF : `7cc48534eda24061301e2d9434beec013847a094a98c5c287271806369af6c3e`. Type bibliothèque native, table dynamique cohérente selon check-oelf-dynamic.py ; table native de symboles contenant l'export de la fonction de test, deux dépendances runtime attendues. Aucune exécution.
- PRX original : 69 504 octets, `0e4d2b08074cc19425e0839ec4edd6e779d5d8ab915d70e9f257fb7de554da1c`.
- PKG **privé de test**, titre `PKML00616`, version 01.00, 6 619 136 octets, SHA-256 `58e36a63e470a36e5627e58867a9de493bf033c7d0a09a7554fb11ad7d4dfb36`. Conversion du consommateur Kit, module de référence et deux composants runtime OpenOrbis déjà épinglés pour tests privés, constructeur PkgTool effectivement vérifié, validation du PKG et extraction PFS PASS (5 fichiers attendus, empreintes correspondantes). Aucun autre module ni droit ajouté.

## 🎮 Procédure de sonde empaquetée
- [x] Produire et vérifier hors console le PKG de référence contenant le module original et le consommateur ; le mode module de production du Kit reste à qualifier.
- [ ] Sur PS4 personnelle, lancer la sonde après coordination. Relever les messages MODULE_PROBE : BEGIN, LOAD, RESOLVE, CALL, UNLOAD, END.
- [ ] Vérifier le retour attendu ; un échec est un résultat, ne jamais contourner le refus. Ne rien conclure sur les modules téléchargés.

## 📊 Résultat matériel et candidat suivant

🔴 01.00 (30 décembre 02:21) : l'exécution est confirmée, retour au menu et marqueurs BEGIN puis END FAIL LOAD. Le numéro a été perdu car la fonction de journalisation a écrit littéralement %s. Aucun appel ni déchargement testé.

🔴 01.01 : seule la journalisation a évolué (chaîne déjà formatée, code décimal et hexadécimal, marqueur versionné). Source f8ca99e1e766822db8c23a882b093680dfba3abd, ELF 4b807c297a2815f4c44057bb0b10667ad85ee9335915257a587c1bf61e5ba17c, PKG 6 619 136 octets SHA-256 cff68c86a98f630e0b53e4ec3041bc7f30b8175045975017d882f04f3802db33. Module de référence, runtime et icône inchangés ; validation PKG, APP_VER et extraction PFS PASS. Transfert FTP confirmé par relecture SHA-256. Essai matériel à 02:29–02:30 : BEGIN packaged-only version=01.01 ; LOAD rc=-2147352554 hex=0x80020016 ; END FAIL LOAD. Le code correspond à ORBIS_KERNEL_ERROR_EINVAL dans les en-têtes du SDK actif. Résolution, appel et déchargement non exécutés. La cause exacte (argument, format ou autre contrainte de chargement) reste à établir par comparaison des contrats documentés, sans contourner les protections.

Aucune diffusion publique. Une réussite démontrerait exclusivement le module **empaqueté**, pas le téléchargement de code par Kodi.


## 🧪 Diagnostic structurel après EINVAL

Le module de référence produit par LLVM 23.1.8 ne respecte pas le contrat de segments du convertisseur épinglé : l'ELF présente deux GNU_RELRO, le résultat OELF présente deux SCE_RELRO et deux PT_LOAD dont les plages virtuelles coïncident. Le convertisseur documente le traitement d'un seul segment GNU_RELRO dans son générateur de program headers. C'est une anomalie objective hors console, mais pas une preuve du motif exact du refus par le noyau.

Le contrôle check_module_layout.py, testé par test_module_layout.py (six cas hôte réussis), rejette l'ELF et l'OELF historiques ; il vérifie les plages et tailles, l'alignement, l'absence de segments simultanément inscriptibles et exécutables et l'unicité de RELRO pour ce convertisseur. Deux essais de liaison conservant RELRO et ajoutant la résolution immédiate ont encore généré deux GNU_RELRO. Aucun nouveau PRX ni PKG n'a été envoyé. Ne pas modifier le fichier natif après conversion ni supprimer les protections pour le faire accepter ; un futur mode module doit produire une disposition correcte à la liaison et passer ce contrôle avant toute qualification réelle.

Références : [exemple d'utilisation OpenOrbis v0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/b458dfd9d2f5c40aa249b127c9b9b4488afdc686/samples/using_library/using_library/main.cpp), [générateur des en-têtes du convertisseur épinglé](https://github.com/OpenOrbis/create-fself/blob/f2da6229684ce320f673c06fceac9c218f621788/pkg/oelf/OELFGenProgramHeaders.go).
