# Admission disque du Kit et des consommateurs

> Version 0.8 | 2026-12-30 14:15 (Europe/Paris)

## Périmètre

Le premier appel intégré est [seed-build-tree.sh](seed-build-tree.sh).
Sur une machine non configurée, le parcours portable affiche **admission disque inactive**. Dès que le répertoire administré `/var/lib/ps4-kit` existe, le garde devient obligatoire pour les entrées Kit, même lorsque le lanceur ne transmet pas de variable (#667). Un répertoire invalide ou un verrou absent ne désactive pas le garde : l’admission refuse. `PS4_KIT_DISK_GUARD=required` reste utilisable pour imposer la vérification explicitement ; une autre valeur est refusée. Un FD hérité impose également le garde. Dans ces cas, toute erreur bloque la copie, sans repli.
Le script lance alors [disk_guard.py](disk_guard.py) avant verify, mkdir et copie.
Le pic est la taille apparente du sysroot (liens comptés séparément).
La marge initiale de 5 Go couvre notamment les blocs et métadonnées.
Cette estimation doit encore être calibrée. Aucune réservation système
ne protège contre un autre programme ignorant le protocole.

Le suivi du journal actif est désormais immédiat : lecture des blocs disponibles et flush à chaque bloc, sans attendre 64 Kio ni synchronisation disque à chaque ligne (#592).

## 📏 Budgets du Kit

Même activation pour les commandes suivantes, avec une marge de 5 Go.
Le garde vérifie aussi le volume des temporaires. Un refus rend le code 75.
Les aides et la vérification seule restent libres.

| Entrée | Pic estimé en octets |
|---|---:|
| prepare | taille décompressée XZ de LLVM + 500 000 000 |
| runtime, kit-test | 500 000 000 par commande |
| export | 500 000 000 + deux fois la taille des fichiers du commit Mesa si source fournie |
| check | 1 000 000 000 |

Sur Ubuntu-26.04, au commit bb9948b, le maximum observé par
`du -sB1` dans un TMPDIR dédié pendant `PS4_KIT_DISK_GUARD=required ./ps4-kit check`
atteint 20 983 808 octets (pause de 50 ms entre mesures, pics brefs possibles).
Ce contrôle hôte ne couvre pas le mode avec SDK.

Sur le même poste, au commit d7ee37e, le parcours
`toolchain/export-sdk.py runtime --sdk <export Kodi c9cef58> --output <répertoire neuf>`
sous admission obligatoire a réussi (verrou windows-C, même inode 52518,
budget 500 Mo et marge 5 Go). Le maximum échantillonné toutes les 100 ms
dans un TMPDIR dédié était de 389 120 octets alloués ; 17 entrées produites,
ensemble de wrappers inchangé. Le temporaire a été retiré, le SDK actif
n'a pas été modifié. Cette mesure couvre le runtime seul, pas l'export
complet ni le contrôle avec SDK.

Les sorties historiques kit-test 53903f8 occupent 123 691 008 octets
en Debug et 110 678 016 en Release. Le répertoire SDK c9cef58 occupe
126 291 968 octets. Ces tailles finales servent de repères uniquement.
Mesurer les pics complets avant activation durable, y compris les temporaires
et le stage de packaging. Les recettes autonomes restent à intégrer.

## Préparation de la machine

Linux, Python ≥ 3.9, GNU du, procfs et flock local sont requis.
### Installation unique hors activité

Utiliser un groupe Linux dédié existant (ici ps4kit) limité aux deux
comptes. Vérifier avec id et getfacl que les parents sont sûrs, sans ACL
nommée ni ACL par défaut. Le stockage /var/lib doit être local, persistant
et commun. Depuis une session d'administration autorisée, une seule fois
par volume, adapter la clé ci-dessous. La création exclusive conserve
tout inode existant. Une erreur de droits ou de configuration impose
une inspection hors activité, jamais une recréation automatique.

```bash
python3 -I -B - windows-C ps4kit <<'PY'
import grp, os, pathlib, re, sys
key, group = sys.argv[1:]
if os.geteuid() or not re.fullmatch(r"windows-C|[0-9]+:[0-9]+", key):
    raise SystemExit("root et clé de volume valide requis")
gid = grp.getgrnam(group).gr_gid
root = pathlib.Path("/var/lib/ps4-kit")
os.umask(0o027)
try:
    root.mkdir(mode=0o750)
except FileExistsError:
    pass
else:
    os.chown(root, 0, gid)
for path, mode in [(root, 0o40750), (root / (key + ".lock"), 0o100640)]:
    if path != root:
        try:
            fd = os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o640)
        except FileExistsError:
            pass
        else:
            os.fchown(fd, 0, gid)
            os.close(fd)
    s = path.lstat()
    if (s.st_uid, s.st_gid, s.st_mode) != (0, gid, mode) or (
            path != root and (s.st_nlink != 1 or s.st_size)):
        raise SystemExit(f"Configuration inattendue {path}")
    print(path, s.st_dev, s.st_ino)
PY
```

- Linux natif sur volume bloc direct, nom MAJEUR:MINEUR.lock selon
  stat du répertoire cible existant le plus proche. Les alias du même
  système de fichiers partagent le verrou. Exclure les montages virtuels,
  réseaux, volumes composites et autres topologies non qualifiées.
- WSL2, unique distribution et même /var/lib pour développeur et runner,
  nom windows-C.lock. Exiger une racine ext4 standard, ext4.vhdx sur C,
  interop PowerShell et /mnt/c. Vérifier manuellement la correspondance
  distribution/VHDX et l'absence de redirections avant activation.
  La sonde consulte Lxss et compare le volume du VHDX à C sous verrou.
  Les distributions distinctes, écritures Windows natives, volumes
  supplémentaires et chemins DrvFS ne sont pas couverts.

### Qualification avant activation

Après le prochain PKG correctif, contrôler les ACL effectives et exécuter
sous chaque compte, sur la même destination, sans build ni allocation
significative, la commande suivante. Lancer le second pendant le premier.

```bash
python3 -B scripts/disk_guard.py --dest "$workspace" \
    --peak-bytes 1 --margin-bytes 1 -- sleep 15
```

Exiger la même clé, le même périphérique, inode et groupe dans les deux
messages d'admission. Le second doit attendre la fin du premier. Vérifier
l'espace hôte annoncé avec Windows et la destination avec df, puis
calibrer la marge du seed sur une copie autorisée. Après activation,
contrôler le message d'admission active sur les deux parcours. En cas
de changement du numéro de périphérique Linux, requalifier la clé.
Ne jamais supprimer ni remplacer un fichier de verrou en service.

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

## 🧹 Journaux gérés par workspace

Utiliser [managed-log.py](managed-log.py) pour les commandes de
configuration, compilation et kit-test. Il remplace `tee` au point
d'entrée sous le verrou du workspace et transmet le FD d'admission
aux commandes enfants :

```bash
python3 -B scripts/managed-log.py --root "$workspace" run build -- ninja -C "$workspace"
python3 -B scripts/managed-log.py --root "$workspace" sweep
```

Seuls trois noms de jobs sont gérés (`configure`, `build`, `kit-test`).
Un journal actif `<job>.running.log` et le dernier terminé
`<job>.log` suffisent ; un échec reste disponible pendant la tentative
suivante, puis le dernier résultat remplace le précédent. Un journal
interrompu est conservé comme dernier échec avant une nouvelle tentative.
Une petite preuve `.<job>-log.json` conserve statut, code, date, taille,
identité et SHA-256, même après retrait. Le verrou local des journaux
s'insère après le verrou workspace, jamais avant le garde de volume.

Le plan est en lecture seule. La rétention automatique après chaque
commande requiert un FD de garde valide ; `sweep --apply` exige aussi ce
FD hérité, par exemple sous un appel du garde Kit. Le délai des journaux
**réussis** est de 14 jours par défaut (7–14 via
`PS4_KIT_LOG_TTL_DAYS`) et le budget logique total par workspace de
1 Go (`PS4_KIT_LOG_BUDGET_BYTES`). Retirer en priorité les réussites
expirées puis les plus anciennes jusqu'au quota, seulement si le SHA
et l'identité concordent. Les journaux inconnus, actifs, interrompus,
en échec ou épinglés (`--pin JOB`) sont protégés ; un dépassement dû à
ces exceptions est affiché, pas masqué. Le dernier échec ne disparaît
qu'après un nouveau résultat du même job. Les journaux matériels/klog,
traces et symboles de candidats protégés restent hors de ce périmètre.

Sept tests locaux vérifient ces mécanismes sur fixtures, et le
29/12/2026 le garde réel windows-C (inode 52518) a effectivement
retiré une réussite de 19 octets sous un quota de 10 et conservé
un échec de 15 octets avec code 7. Aucun journal historique réel ni
donnée personnelle supprimé. Le sample kit-test emploie le gestionnaire
pour CMake, Ninja et la commande de packaging sous le garde existant ;
les recettes autonomes, l'entretien périodique des workspaces connus et
la sauvegarde des preuves synthétiques Git restent à livrer.

## Vérification et suite

`python3 -B scripts/test_disk_guard.py -v` exerce des processus Linux réels
avec volumes, comptes et capacités simulés, et un faux export. Le mode
`--seed-only` de test-unified-sdk.sh s'arrête après les trois appels
à seed, avant les tests de compilation. La CI hôte exécute ces tests.

Pour #579 et Nabouna32/Kodi-PS4#898, brancher ensuite les autres producteurs
et le consommateur unique après qualification machine. Garder le SDK actif
précompilé depuis main qualifié, Ninja Debug incrémental et ccache natif
borné si utile. Prévoir le retrait des seules sorties générées remplacées,
validées, reproductibles et sans référence, sous verrou. Conserver les preuves
légères Git, le dernier échec pertinent et les traces épinglées lors de la
rotation des logs projet (7 à 14 jours, budget configurable). Ce lot
ne lance aucune purge ni promotion.
