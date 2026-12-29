# Admission disque du Kit et des consommateurs

> Version 0.1 | 2026-12-29 10:28 (Europe/Paris)

## Périmètre

Le premier appel intégré est [seed-build-tree.sh](seed-build-tree.sh).
Il lance [disk_guard.py](disk_guard.py) avant verify, mkdir et copie.
Le pic est la taille apparente du sysroot (liens comptés séparément).
La marge initiale de 5 Go couvre notamment les blocs et métadonnées.
Cette estimation doit encore être calibrée. Aucune réservation système
ne protège contre un autre programme ignorant le protocole.

## Préparation de la machine

Linux, Python ≥ 3.9, GNU du, procfs et flock local sont requis.
Le responsable du poste doit provisionner au démarrage, avant tout job,
un répertoire /run/ps4-kit appartenant à root (0755) et un fichier
régulier vide par volume (root, groupe commun, 0640). Aucun droit
d'écriture pour le groupe. Ne jamais remplacer ni supprimer un verrou
en service. L'ouverture en lecture suffit pour flock local.
Vérifier sous les deux comptes le même couple périphérique/inode et
une exclusion effective. Aucun repli vers un verrou privé en cas d'erreur.

- Linux natif sur volume bloc direct, nom MAJEUR:MINEUR.lock selon
  stat du répertoire cible existant le plus proche. Les alias du même
  système de fichiers partagent le verrou. Exclure les montages virtuels,
  réseaux, volumes composites et autres topologies non qualifiées.
- WSL2, unique distribution et même /run pour développeur et runner,
  nom windows-C.lock. Exiger une racine ext4 standard, ext4.vhdx sur C,
  interop PowerShell et /mnt/c. Vérifier manuellement la correspondance
  distribution/VHDX et l'absence de redirections avant activation.
  La sonde consulte Lxss et compare le volume du VHDX à C sous verrou.
  Les distributions distinctes, écritures Windows natives, volumes
  supplémentaires et chemins DrvFS ne sont pas couverts.

> [!WARNING]
> Sans provisionnement, seed échoue volontairement. Qualifier les ACL,
> le mapping réel, les seuils et le coût de copie avant déploiement.
> Ne pas lancer deux domaines de verrouillage sur un même volume.

## Appel Kodi et runner

Depuis le checkout Kit unique, utiliser le même script avant tout verrou
de recette, workspace, SDK ou cache. Les lectures seules restent libres.

```bash
python3 -B "$KIT/scripts/disk_guard.py" --dest "$workspace" \
  --peak-bytes "$peak" --margin-bytes "$margin" -- "$outil" "$@"
```

- Fournir deux entiers positifs en octets pour le pic additionnel cumulé
  de toute la commande et sa marge. Un seul volume par transaction.
  Exécuter les appels imbriqués en série, sans augmenter le budget parent.
  Conserver PS4_KIT_DISK_FD et le transmettre explicitement en Python
  avec `pass_fds=(int(os.environ["PS4_KIT_DISK_FD"]),)`.
  Ne jamais déverrouiller le FD. En cas de perte du FD, conserver la variable
  pour faire refuser l'appel. Ne pas lancer de tâche détachée.
- Chaque admission vérifie le verrou puis remesure. Sous 200 Go hôte,
  avertissement. Sous 100 Go hôte, mesure inconnue, verrou invalide ou
  espace inférieur au pic plus marge sur l'hôte ou la destination,
  refus (75). Go décimaux. Propager les échecs sans relance hors garde.
- Deux processus transitoires attendent les descendants Linux. TERM, INT
  et HUP sont transmis au groupe de travail. Un processus qui ignore
  l'arrêt peut prolonger l'attente. Après SIGKILL isolé du lanceur,
  le travail peut continuer sous verrou. La disparition simultanée des
  deux surveillants et les processus Windows extérieurs restent hors garantie.

## Vérification et suite

`python3 -B scripts/test_disk_guard.py -v` exerce des processus Linux réels
avec volumes, comptes et capacités simulés, et un faux export.

Pour #579 et Nabouna32/Kodi-PS4#898, brancher ensuite les autres producteurs
et le consommateur unique après qualification machine. Garder le SDK actif
précompilé depuis main qualifié, Ninja Debug incrémental et ccache natif
borné si utile. Prévoir le retrait des seules sorties générées remplacées,
validées, reproductibles et sans référence, sous verrou. Conserver les preuves
légères Git, le dernier échec pertinent et les traces épinglées lors de la
rotation des logs projet (7 à 14 jours, budget configurable). Ce lot
ne lance aucune purge ni promotion.
