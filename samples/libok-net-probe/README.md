# 🔬 Sonde réseau, stockage et PRX Orbis

> Version : 1.9 | Dernière mise à jour : 2026-12-30 03:58 (Europe/Paris)

## 📌 Résumé

La sonde compare UDP/1900, UDP/5353, le contexte Orbis et l’accès à une clé USB déjà détectée.
La variante privilégiée 01.03 saute le chargement PRX après l’arrêt de la console observé avec la variante 01.02.
Le montage USB appelle sys_mount_in_sandbox() ; aucun débranchement de la clé n’est demandé.

> [!WARNING]
> La variante privilégiée conserve les identifiants et capacités appliqués par libok jusqu’à la fin du processus. La 01.02 a été suivie d’un arrêt de la console au moment où le code allait appeler le chargeur PRX. La cause exacte n’est pas isolée ; la 01.03 saute cet appel.

## 🔧 Variantes

| PKG | Contexte | Identifiant |
| --- | --- | --- |
| IV0000-KITN00618_00-LIBOKNORM0000001.pkg | Normal : ne rappelle pas sys_init_net_caps() | KITN00618 |
| IV0000-KITP00618_00-LIBOKPRIV0000001.pkg | Privilégié : appelle sys_init_net_caps() et garde ce contexte | KITP00618 |

Les deux binaires lient statiquement les sources libok pour lire le contexte et appeler le montage sandbox. Dans la variante normale, sys_mount_in_sandbox() effectue son élévation temporaire interne puis restaure le contexte ; cela ne constitue pas une élévation persistante du processus.

## 🧪 Essais inclus

- UDP : socket, SO_REUSEADDR, bind, IP_ADD_MEMBERSHIP et fermeture pour SSDP 239.255.255.250:1900 et mDNS 224.0.0.251:5353.
- mDNS : répétition avec SO_REUSEPORT pour tester le conflit de port observé. La sonde consigne chaque retour et errno ; elle ne présume pas que cette option résout le conflit.
- Contexte : valeurs avant/après, UID/GID, capacités et conservation de node, cdir, rdir, jdir.
- PRX : uniquement dans la variante normale, chargement depuis /app0, résolution/appel/déchargement, puis copie dans /data et essai de chargement. La variante privilégiée 01.03 saute toute cette phase.
- USB : sys_mount_in_sandbox("/mnt/usb0", "usb0"), puis énumération, lecture d’un octet et écritures des rapports sur la clé déjà détectée.
- /app0 : ouverture et fstat.

La version précédente de la sonde PRX avait retourné 0x80020016 (EINVAL). Son artefact avait plusieurs segments RELRO et des plages de chargement superposées, incompatibles avec le convertisseur utilisé. La nouvelle source du module inclut le paramètre de module attendu et passe le contrôle de disposition avant conversion. Chargement PRX normal vérifié sur console ; le cas privilégié reste à investiguer.

Les journaux détaillés sont écrits sur stderr, dans /data/probe_result.txt et dans les fichiers de rapport propres à chaque variante. Si le montage et l’écriture USB réussissent, des copies sont aussi enregistrées sous /usb0.

## 🔨 Construction et vérifications locales

Le script construit les deux variantes, compile le PRX avec le CRT OpenOrbis épinglé, valide la disposition ELF puis OELF, et produit deux PKG. Il exige un dossier de sortie neuf :

    ./ps4-kit build debug -- bash samples/libok-net-probe/build.sh /tmp/libok-net-probe

Vérifications effectuées pour cette révision :

- Compilation debug des variantes normale et privilégiée 01.03 : PASS.
- Contrôle de disposition ELF/OELF : PASS, segments non superposés.
- Création des deux PKG : PASS avec le PkgTool corrigé du checkout Kodi.
- PKG privilégié 01.03 transféré par FTP puis relu : SHA-256 local et distant identiques.
- Exécution réelle privilégiée 01.03 : terminée, retour à l’accueil, rapport FTP récupéré.

Le PKG OpenOrbis fourni directement échouait ici faute de bibliothèque SSL utilisable. La construction a été faite avec le PkgTool fixe du projet; aucune modification de l’environnement système n’a été nécessaire.

## 📊 Résultats matériels

### Variante normale 01.02

- SSDP 239.255.255.250:1900 : socket, bind et adhésion multicast réussissent.
- mDNS 224.0.0.251:5353 : bind refusé avec EACCES (13), avec et sans SO_REUSEPORT.
- PRX /app0 : chargement, résolution, appel et déchargement réussis.
- PRX copié dans /data : chargement refusé avec EACCES (13).
- USB déjà détectée après redémarrage : montage, énumération, lecture d’un octet et écritures de rapport réussis.

### Variante privilégiée 01.02

- sys_init_net_caps() retourne 0 ; UID/GID, capacités, type de processus et sonyctx sont confirmés privilégiés ; les chemins restent inchangés.
- SSDP réussit.
- mDNS : bind seul renvoie EADDRINUSE (48) ; avec SO_REUSEPORT, bind et adhésion multicast réussissent.
- Klog s’arrête après mDNS, à l’entrée de la phase de chargement PRX. Aucun retour de sceKernelLoadStartModule() n’est journalisé ; la console a ensuite été retrouvée éteinte.
- Le chargeur est le déclencheur probable, car c’est l’appel suivant dans le code, mais la trace ne prouve pas si le blocage vient du chargeur ou du contexte privilégié.

### Variante privilégiée 01.03

- Le chargement PRX est sauté. La sonde termine avec libok-net-probe end status=complete et revient à l’accueil.
- SSDP réussit ; mDNS bind + adhésion réussissent avec SO_REUSEPORT, après élévation.
- sys_mount_in_sandbox(/mnt/usb0, usb0) retourne 0 ; /usb0 s’ouvre, 12 entrées sont listées, un octet est lu et les deux rapports sont écrits sur la clé (errno=0).
- /app0 s’ouvre et fstat réussit.
- Le rapport détaillé a été récupéré par FTP. Les tests de branchement à chaud restent hors périmètre.

## 🎮 Procédure sur PS4

La variante privilégiée 01.03 a déjà été lancée et son rapport récupéré. Ne pas relancer la 01.02 privilégiée, qui a précédé l’arrêt de la console. La variante normale 01.03 a été construite, mais n’a pas été lancée sur la console.

La sonde qualifie les appels socket et l’accès disque ; elle ne valide pas à elle seule le fonctionnement complet d’UPnP/mDNS dans Kodi ni le chargement dynamique d’extensions Kodi.
