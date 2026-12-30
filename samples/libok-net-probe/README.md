# 🔬 Sonde réseau, stockage et PRX Orbis

> Version : 1.7 | Dernière mise à jour : 2026-12-30 03:20 (Europe/Paris)

## 📌 Résumé

Deux PKG exécutent les mêmes essais, avec et sans élévation persistante par sys_init_net_caps().
La sonde compare UDP/1900 et UDP/5353, charge un PRX depuis /app0 puis une copie dans /data, et teste USB et /app0.
Le montage USB utilise toujours sys_mount_in_sandbox() ; le cas de branchement à chaud demande une manipulation pendant le délai indiqué.

> [!WARNING]
> La variante privilégiée conserve les identifiants et capacités appliqués par libok jusqu’à la fin du processus. Les deux PKG sont réservés à la console personnelle de qualification.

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
- PRX : chargement du module original depuis /app0/sce_module/libKitProbeApp0.prx, résolution et appel de ps4kit_module_probe, puis déchargement. Une seconde copie, au nom de module distinct, est écrite dans /data et testée séparément.
- USB : délai de 20 secondes avant sys_mount_in_sandbox("/mnt/usb0", "usb0"), puis énumération, lecture d’un octet et écritures des rapports.
- /app0 : ouverture et fstat.

La version précédente de la sonde PRX avait retourné 0x80020016 (EINVAL). Son artefact avait plusieurs segments RELRO et des plages de chargement superposées, incompatibles avec le convertisseur utilisé. La nouvelle source du module inclut le paramètre de module attendu et passe le contrôle de disposition avant conversion. Cela ne prouve pas encore que le noyau acceptera le chargement : seuls les essais réels pourront le dire.

Les journaux détaillés sont écrits sur stderr, dans /data/probe_result.txt et dans les fichiers de rapport propres à chaque variante. Si le montage et l’écriture USB réussissent, des copies sont aussi enregistrées sous /usb0.

## 🔨 Construction et vérifications locales

Le script construit les deux variantes, compile le PRX avec le CRT OpenOrbis épinglé, valide la disposition ELF puis OELF, et produit deux PKG. Il exige un dossier de sortie neuf :

    ./ps4-kit build debug -- bash samples/libok-net-probe/build.sh /tmp/libok-net-probe

Vérifications effectuées pour cette révision :

- Compilation debug des variantes normale et privilégiée : PASS.
- Contrôle de disposition du module ELF et des deux OELF : PASS, segments non superposés et un RELRO.
- pkg_validate sur les deux PKG : PASS.
- Extraction PFS : PASS ; les deux packages contiennent eboot.bin, les deux modules PRX et leurs métadonnées.
- Test matériel de ces nouveaux PKG : en attente.

Le PKG OpenOrbis fourni directement échouait ici faute de bibliothèque SSL utilisable. La construction a été faite avec le PkgTool fixe du projet; aucune modification de l’environnement système n’a été nécessaire.

## 📊 Résultats matériels précédents

| Contrôle | Résultat observé |
| --- | --- |
| sys_init_net_caps() | Retour 0 ; UID/GID à 0, capacités privilégiées présentes et chemins inchangés |
| SSDP 239.255.255.250:1900 | Socket, bind et adhésion multicast réussissent avant et après |
| mDNS 224.0.0.251:5353 | Bind avant : EACCES (13) ; après : EADDRINUSE (48) ; adhésion non atteinte |
| USB après redémarrage | Montage réussi, 10 entrées au premier passage, lecture d’un octet et écriture du rapport réussies |
| USB avant redémarrage | Racine vide ; écriture du rapport refusée avec EACCES (13) |
| /app0 | Ouverture et fstat réussis |

Ces résultats valident l’accès à une clé déjà détectée après le redémarrage. Ils ne valident pas encore l’insertion physique pendant que Kodi ou la sonde tourne. L’essai SO_REUSEPORT et les chargements PRX de cette révision restent à exécuter sur console.

## 🎮 Procédure sur PS4

Installer les deux PKG. Pour chacun, lancer Klog avant l’application. Pour vérifier le branchement à chaud, retirer la clé avant le lancement, démarrer la sonde, puis la rebrancher pendant les 20 secondes annoncées dans Klog. L’application retourne ensuite à l’accueil.

Récupérer /data/probe_result_normal.txt et /data/probe_result_privileged.txt via FTP et comparer :
- les codes de chargement PRX depuis /app0 et /data;
- le résultat du bind mDNS avec et sans SO_REUSEPORT;
- le montage, l’énumération, la lecture et les écritures USB;
- la présence ou l’absence d’élévation persistante dans chaque contexte.

La sonde ne conclut pas sur le téléchargement et l’installation d’un dépôt Kodi : elle qualifie d’abord le chargeur Orbis sur un module original minimal.
