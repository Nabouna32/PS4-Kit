# 🎨 Mesa EGL/GLES — qualification hors écran

> Version : 1.4 | Dernière mise à jour : 2026-12-27 22:15 (Europe/Paris)

## 📌 Résumé

Le profil hors écran associe Mesa 26.0.8, EGL, GLES 2 et 3, Zink et RADV.
La [sonde EGL](../gpu/egl-probe.c) crée un pbuffer de 1 × 1 pixel,
le remplit de rouge et vérifie la couleur lue lors de son exécution.
La commande `./ps4-kit mesa` compile et lie cette sonde.

PS4 Kit utilise le contrat de fichiers du runtime Orbis, sans
dépendre du mode graphique. La qualification conserve un dossier propre
à chaque route : ne pas réutiliser un dossier VideoOut pour la sonde
hors écran. Les preuves de construction et de lien ne valident pas
l’affichage sur console.
Le [rapport du runtime commun](evidence/orbis-mesa-offscreen-runtime.json)
identifie les archives, les imports et la révision associés à la sonde.

## 🧭 Choix et limites

Le bundle v1 (Mesa 26.3.0-devel) est une référence de comparaison, pas une
source de bibliothèques. Le verrou enregistre les fichiers consultés et leurs
empreintes. Les modifications Mesa restent sous la licence de Mesa (MIT et
notices propres aux fichiers). Les entrées OpenOrbis sont vérifiées par archive.
Aucun binaire tiers ni résultat de compilation n'est distribué dans cette PR.

Les six patches activent un profil distinct, sélectionnent RADV statiquement,
vérifient la déclaration de qsort_s (adaptateur TLS Mesa sinon), signalent
l'indisponibilité du compteur CPU BSD du HUD, incluent le frontal DRI commun
sans DRM et déclarent l'initialisation constante des deux pointeurs TLS GLAPI.
Ce dernier changement élimine le symbole d'initialisation dynamique faible
créé par Clang C++ pour une variable C déjà initialisée statiquement.

## 🔧 Reprendre la qualification

Le [verrou](../gpu/orbis-mesa.lock.json) est canonique pour la version, les
empreintes, les options Meson et les cibles Ninja.
Préparer le runtime et les interfaces C selon le README du kit. Les valeurs
des variables ci-dessous sont des chemins absolus distincts :

- KIT : clone du kit
- WORK : dossier candidat Mesa ; RUNTIME : résultat de `./ps4-kit build-runtime` ;
- C_INPUTS : openorbis-link-inputs issu de `./ps4-kit inputs` ;
- OPENORBIS : archive OpenOrbis 0.5.4 verrouillée ;
- ZLIB : archive zlib-1.4.tar.xz verrouillée.

Dans un WORK neuf, récupérer le tag verrouillé dans WORK/mesa-stable, vérifier
son commit, puis appliquer dans l'ordre gpu/mesa-patches/*.patch et
gpu/mesa-orbis-patches/*.patch (git am). Le script vérifie ensuite le rejeu
intégral dans un index privé et l'arbre final, indépendamment des dates de commit.

Récupérer les deux paquets Ubuntu identifiés dans le verrou avec apt-get download
(pas d'installation système), vérifier SHA-256 et extraire avec dpkg-deb -x
dans WORK/host-inputs/mako et WORK/host-inputs/drm, respectivement.
Conserver les .deb dans WORK/host-inputs. Mako utilise les modules Python
de l'hôte ; seuls les headers libdrm sont consommés côté cible.

Reconstruire zlib depuis l'archive vérifiée SHA-512, dans un dossier distinct :

```bash
JOBS=2 bash gpu/prepare-orbis-stat72.sh "$WORK" "$RUNTIME" "$ZLIB"
```

Le script ne télécharge rien, vérifie les entrées préparées, écrit le fichier
cross et les pc isolés, configure/compile Mesa puis compile et lie la sonde :

```bash
cd "$KIT"
./ps4-kit mesa \
  --workspace "$WORK" --runtime "$RUNTIME" --c-inputs "$C_INPUTS" \
  --openorbis-archive "$OPENORBIS" \
  --output "$WORK/qualification-fresh" --jobs 8
```

Un dossier de sortie neuf est requis. Les archives minces sont vérifiées
par leurs membres et restent liées au dossier de build ; ne pas les exporter
seules comme SDK. Le script impose des fournisseurs pour **tous** les imports,
y compris faibles. Il ne lance jamais l'ELF cible.

## 🧪 Vérifications et suite

La preuve [JSON](evidence/orbis-mesa-offscreen.json) identifie les SHA testés,
les archives, les membres et les imports de la sonde ELF64 PIE. La validation du rendu
sur le GPU de la console nécessite d’exécuter la sonde sur PS4.
Pour présenter les images à l’écran, suivre le [guide EGL natif](mesa-native.md).
