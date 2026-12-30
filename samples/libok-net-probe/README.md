# 🔬 Sonde réseau et libok

> Version : 1.3 | Dernière mise à jour : 2026-12-30 02:07 (Europe/Paris)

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

Le script exige un dossier de sortie neuf. Le paquet se trouve sous `/tmp/libok-net-probe/out/`. La compilation et la validation du PKG ont réussi avec PkgTool.Core.dll via .NET 10 ; aucun test sur console n’a encore été réalisé.

## 🧪 Mesures consignées

Pour chacun des deux groupes, avant et après l’appel, la sonde journalise le code retour et l’`errno` exact de `socket(AF_INET, SOCK_DGRAM)`, `SO_REUSEADDR`, `bind(INADDR_ANY:port)`, `IP_ADD_MEMBERSHIP` et `close` :

- UPnP SSDP : `239.255.255.250:1900`
- mDNS : `224.0.0.251:5353`

Elle relève le contexte juste avant puis après `sys_init_net_caps()`, compare les identifiants et valeurs privilégiées, puis compare `node`, `cdir`, `rdir` et `jdir` aux valeurs d’avant l’appel. Elle tente ensuite le montage USB, contrôle l’ouverture et le `fstat` de `/app0`, et écrit le rapport à `/data/probe_result.txt` ainsi qu’à `/usb0/probe_result.txt` si le montage réussit.

Chaque appel réseau est indépendant : un refus d’une étape est inscrit avec son code et son `errno`; les autres contrôles continuent. L’application retourne toujours `0` après la série pour quitter proprement. Le contenu du rapport, pas le code de sortie, détermine les résultats de chaque mesure.

## 🎮 Procédure sur PS4

Le PKG validé doit d’abord être transféré dans `/data/pkg`. L’installation et le lancement sont réservés à l’étape de qualification manuelle sur la console. Pour cette étape, brancher une clé USB sur le slot 0 et connecter la console au réseau local ; après lancement, attendre le retour automatique à l’accueil, puis lire `/data/probe_result.txt` et, si elle existe, la copie sur `/usb0/probe_result.txt`. Conserver le rapport pour comparer les codes avant/après. Ne pas interpréter une adhésion au groupe comme preuve de réception SSDP/mDNS ni comme validation complète d’UPnP, AirTunes, SMB ou NFS.

État matériel : ⚪ non testé.
