# 🧭 Informations système et découverte SSDP Orbis

> Version : 1.1 | Dernière mise à jour : 2026-12-29 23:51 (Europe/Paris)

## 📌 Résumé

Sonde personnelle originale, lecture seule et bornée, #608 / #609.
Elle compare les interfaces POSIX (SIOCGIFCONF, getifaddrs) et NetCtl,
puis trois bind UDP indépendants : port automatique, 1900 (SSDP) avec
SO_REUSEADDR, et 55353. Aucun paquet UDP applicatif n'est envoyé, aucune
adhésion multicast ni serveur persistant. Chaque socket est fermée.
Le résultat des interfaces n'est pas assimilé à une preuve de réception SSDP.

La sonde vérifie le firmware rapporté par sceKernelGetSystemSwVersion
(structure OpenOrbis), disponibilité uname, statvfs de /data, /user et
/app0, et validité des données IPv4/masque/MAC NetCtl. Aucune adresse IP,
MAC, nom d'hôte ni donnée utilisateur ne figure dans le journal ; seules les
capacités de volume et les codes de retour sont observés. Pas de sysctlbyname
sans déclaration attestée, ni température CPU/GPU spéculative. La version
firmware rapportée ne prouve pas une version du noyau.

Sources : [NetCtl OpenOrbis v0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/v0.5.4/include/orbis/NetCtl.h),
[libkernel](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/v0.5.4/include/orbis/libkernel.h),
[ioctl Linux](https://github.com/torvalds/linux/blob/master/include/uapi/linux/sockios.h),
[ioctl FreeBSD](https://github.com/freebsd/freebsd-src/blob/main/sys/sys/sockio.h).
Le SDK exporte la valeur Linux SIOCGIFCONF ; aucune substitution spéculative.
La proof #166 montre que certains binds explicites étaient refusés sur
Orbis tandis que le port automatique avait réussi. Aucune extrapolation à 1900.

## 🔧 Compilation et vérifications

SDK d0dc74a, LLVM 23.1.8. Sous garde disque, ID obtenu par la concaténation
des sources C, CMakeLists et manifeste SDK suivie de SHA-256 (16 caractères).
Compiler l'hôte avec clang-23, puis utiliser CMake Ninja avec le toolchain
SDK en Debug et Release, BUILD_ID explicite. Outputs sous build/platform-check
(ignoré). Le parcours hôte n'ouvre qu'un port automatique et vérifie
statvfs de son répertoire de travail. Ne pas interpréter les résultats hôte
comme Orbis.

Sonde bf881c475495a107 : hôte RC0 (interfaces, bind automatique et statvfs
réussis), liaisons D/R réussies. SHA256 Debug
fcc1a49c1645cd6faffbb3858b3d6f47315155dc39e343e82619facd58073450,
Release 75ee6f5fcf0ed1de2f9b8f53e131c1576a178cd5e1b1ff8f1d09cadbeb994f59.
Aucun résultat matériel acquis.

## 🎮 Essai PS4

PKG privé 01.00 (titre PKPL00609, PS4 Kit - Platform Check), build bf881c475495a107, 6 619 136 octets, SHA256 `a44d9b2bbcf3148d52aa704042b279a49d520c995ada8fb30c6392f97f634c28`. Eboot produit par create-fself Kit verrouillé, deux stubs OpenOrbis 0.5.4 à empreintes vérifiées, aucun right.sprx ; PkgTool verrouillé, validation et extraction PASS. Transfert FTP privé et taille distante vérifiée, installation attendue. Aucune diffusion publique.

Quitter Kodi, lancer exclusivement le PKG de test identifié après
coordination avec Benjamin, attendre retour au menu. Journal neuf
`/data/ps4-kit/platform609-bf881c475495a107.log` (PLATFORM BEGIN/END).
Récupérer uniquement ce journal par FTP privé ; ne pas relancer le même ID
pour écraser un journal. Les échecs de journal restent distincts des
opérations sondées. Aucun service Windows ni réglage PS4 n'est modifié.
