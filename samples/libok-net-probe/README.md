# 🔬 Sonde réseau et libok

> Version : 1.6 | Dernière mise à jour : 2026-12-30 02:48 (Europe/Paris)

## 📌 Résumé

Cette application compare les appels UDP multicast avant et après `sys_init_net_caps()`.
Elle journalise le contexte appliqué, le montage de `/mnt/usb0` sous `/usb0` et l’ouverture de `/app0`.

> [!WARNING]
> `sys_init_net_caps()` applique durablement au processus les identifiants et champs de capacité privilégiés contenus dans `libok`. Les primitives de la bibliothèque accèdent au noyau. Ne lancer le PKG que sur la console personnelle prévue pour cette qualification ; aucun résultat n’est déduit de la compilation seule.

## 🔧 Contenu et compilation

Les sources de `libok` proviennent du projet privé `ps4-libjbc`. Elles sont incluses dans cet exemple pour tester un paquet autonome, sans dépendance de bibliothèque applicative séparée. Le script compile `kernelrw.c`, `sys_helper.c` et `utils.c` pour Orbis, crée `libok.a` avec `llvm-ar`, vérifie ses symboles, puis la lie statiquement dans l’exécutable. Le `defs.h` de cet exemple s’appuie sur les types et constantes des en-têtes Orbis du Kit pour éviter les collisions avec les en-têtes BSD ; les wrappers syscall internes de `utils.c` ont un préfixe `libok_` pour ne pas entrer en collision avec les fonctions libc. `make-pkg.sh` ajoute aussi les fichiers standard nécessaires au paquet OpenOrbis.

Préparer un export PS4 Kit qualifié et OpenOrbis 0.5.4. Le script doit pouvoir trouver `create-fself`, `llvm-ar`, `clang` et `PkgTool`. Si l’exécutable autonome PkgTool ne démarre pas faute de libssl compatible, utiliser son assemblage .NET installé :

```bash
PKGTOOL='dotnet /chemin/vers/PkgTool.Core.dll' ./ps4-kit build debug -- bash samples/libok-net-probe/build.sh /tmp/libok-net-probe
```

Le script exige un dossier de sortie neuf. Le paquet se trouve sous `/tmp/libok-net-probe/out/`. Compilation, validation PkgTool, transfert FTP et exécution sur PS4 : PASS pour la sonde version 1.2 (PKG SHA-256 `9b8702b5de77bf8da8b668c57f3f9173508ed594e3effd97ce7808d091b19b55`).

## 🧪 Résultats sur la console

Deux lancements de la sonde ont produit le même résultat. Le second a été capturé par Klog GoldHEN via TCP/3232 et le rapport a été récupéré par FTP.

| Contrôle | Résultat observé |
| --- | --- |
| Contexte | `sys_init_net_caps rc=0`; UID/GID à 0, capacités privilégiées appliquées, chemins `node/cdir/rdir/jdir` inchangés |
| SSDP `239.255.255.250:1900` | socket, bind et `IP_ADD_MEMBERSHIP` réussissent avant et après |
| mDNS `224.0.0.251:5353` | bind avant : `errno=13 (EACCES)` ; après : `errno=48 (EADDRINUSE)` ; pas d’adhésion au groupe |
| Montage USB | `sys_mount_in_sandbox rc=0` |
| Rapport sur USB v1 avant redémarrage | écriture de `/usb0/probe_result.txt` échoue avec `errno=13 (EACCES)` |
| USB v2 après redémarrage | 10 entrées énumérées ; lecture d’un octet d’un fichier média réussie ; écriture du rapport réussie |
| `/app0` | ouverture et `fstat` réussis |

La v1 avait échoué à écrire lorsque la clé était mal détectée après redémarrage ; la v2, exécutée après un redémarrage où GoldHEN voyait la clé, a pu lire un fichier et écrire son rapport. Klog confirme que les deux lancements v2 sont revenus normalement à l’accueil. L’occupation de UDP/5353 reste distincte et son propriétaire n’est pas identifié.\n\nLa v2 relit le contexte après le montage, rappelle explicitement `sys_init_net_caps()` juste avant les accès disque, puis énumère `/usb0` et lit un octet du premier fichier régulier. Après redémarrage de la PS4, elle a énuméré 10 entrées, ouvert un fichier média et lu un octet ; l’écriture de `/usb0/probe_result.txt` a réussi. Le second lancement a compté 11 entrées, le rapport du premier passage étant alors sur la clé. Son PKG est version système `01.01`, taille 6 619 136 octets, SHA-256 `351927c5bf4a38794dc9f12a848f28d9c7193bf1467b95cc20ebbf43ca1f42d2`.

## 🧪 Mesures consignées

Pour chacun des deux groupes, avant et après l’appel, la sonde journalise le code retour et l’`errno` exact de `socket(AF_INET, SOCK_DGRAM)`, `SO_REUSEADDR`, `bind(INADDR_ANY:port)`, `IP_ADD_MEMBERSHIP` et `close` :

- UPnP SSDP : `239.255.255.250:1900`
- mDNS : `224.0.0.251:5353`

Elle relève le contexte juste avant puis après `sys_init_net_caps()`, compare les identifiants et valeurs privilégiées, puis compare `node`, `cdir`, `rdir` et `jdir` aux valeurs d’avant l’appel. Elle tente ensuite le montage USB et contrôle l’ouverture et le `fstat` de `/app0`. Chaque tentative d’écriture de rapport expose son erreur propre, indépendamment du succès du montage.

Chaque appel réseau est indépendant : un refus d’une étape est inscrit avec son code et son `errno`; les autres contrôles continuent. L’application retourne toujours `0` après la série pour quitter proprement. Le contenu du rapport, pas le code de sortie, détermine les résultats de chaque mesure.

## 🎮 Procédure sur PS4

Le PKG validé doit d’abord être transféré dans `/data/pkg`. L’installation et le lancement sont réservés à l’étape de qualification manuelle sur la console. Pour une nouvelle mesure réseau, démarrer Klog avant la sonde ; le serveur GoldHEN utilisé ici répond sur TCP/3232. Après le retour automatique à l’accueil, récupérer `/data/probe_result.txt` et comparer les journaux. Ne pas interpréter une adhésion au groupe comme preuve de réception SSDP/mDNS ni comme validation complète d’UPnP, AirTunes, SMB ou NFS.

État matériel : 🟢 montage, énumération, lecture d’un octet et écriture USB confirmés après redémarrage ; cause de l’occupation de UDP/5353 reste à vérifier.
