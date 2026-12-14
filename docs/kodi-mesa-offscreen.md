# 🎨 Mesa EGL/GLES pour Kodi — qualification hors écran

Version 1 · 2026-12-15 00:56 (Europe/Paris)

## 📌 Résumé

Mesa 26.0.8, 35 patches RADV existants et 6 adaptations du profil Kodi.
Clang 22.1.2, runtime LLVM 22 wchar_t 16 bits, zlib 1.3 reconstruite.
Le profil historique du kit reste inchangé. Le profil Kodi est hors écran :
EGL surfaceless/pbuffer, GLES2/3, Zink et RADV statiques, sans DRM.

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

Le [verrou](../gpu/kodi-mesa.lock.json) est canonique pour la version, les
empreintes, les options Meson et les cibles Ninja.
Préparer le runtime et les interfaces C selon le README du kit. Les valeurs
des variables ci-dessous sont des chemins absolus distincts :

- KIT : clone du kit ; KODI : clone de Kodi-PS4 contenant probes/graphics ;
- WORK : dossier candidat Mesa ; RUNTIME : résultat de build-kodi-runtime ;
- C_INPUTS : openorbis-link-inputs issu de qualify-kodi-link ;
- OPENORBIS : archive OpenOrbis 0.5.4 verrouillée ;
- ZLIB : archive zlib-1.3.tar.xz verrouillée.

Dans un WORK neuf, récupérer le tag verrouillé dans WORK/mesa-stable, vérifier
son commit, puis appliquer dans l'ordre gpu/mesa-patches/*.patch et
gpu/mesa-kodi-patches/*.patch (git am). Le script vérifie ensuite le rejeu
intégral dans un index privé et l'arbre final, indépendamment des dates de commit.

Récupérer les deux paquets Ubuntu identifiés dans le verrou avec apt-get download
(pas d'installation système), vérifier SHA-256 et extraire avec dpkg-deb -x
dans WORK/host-inputs/mako et WORK/host-inputs/drm, respectivement.
Conserver les .deb dans WORK/host-inputs. Mako utilise les modules Python
de l'hôte ; seuls les headers libdrm sont consommés côté cible.

Reconstruire zlib depuis l'archive vérifiée SHA-512, dans un dossier distinct :

\`\`\`bash
tar -xJf "$ZLIB" -C "$WORK"
flags="--target=x86_64-pc-freebsd12-elf -D_GNU_SOURCE -D__PS4__ -D__ORBIS__ -D__OPENORBIS__ -fPIC -march=btver2 -fshort-wchar --sysroot=$RUNTIME/base -isystem $RUNTIME/sysroot/libc-overlay -isystem $RUNTIME/base/include"
cmake -S "$WORK/zlib-1.3" -B "$WORK/zlib-build" -G Ninja \
  -DCMAKE_SYSTEM_NAME=FreeBSD -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=/usr/bin/clang-22 \
  -DCMAKE_AR=/usr/bin/llvm-ar-22 -DCMAKE_RANLIB=/usr/bin/llvm-ranlib-22 \
  -DCMAKE_C_FLAGS="$flags" -DZLIB_BUILD_EXAMPLES=OFF
cmake --build "$WORK/zlib-build" --target zlibstatic
mkdir -p "$WORK/target-zlib/lib" "$WORK/target-zlib/include"
cp "$WORK/zlib-build/libz.a" "$WORK/target-zlib/lib/"
cp "$WORK/zlib-1.3/zlib.h" "$WORK/zlib-build/zconf.h" "$WORK/target-zlib/include/"
\`\`\`

Le script ne télécharge rien, vérifie les entrées préparées, écrit le fichier
cross et les pc isolés, configure/compile Mesa puis compile et lie la sonde :

\`\`\`bash
cd "$KIT"
python3 -B gpu/qualify-kodi-mesa.py \
  --workspace "$WORK" --runtime "$RUNTIME" --c-inputs "$C_INPUTS" \
  --openorbis-archive "$OPENORBIS" --kodi "$KODI" \
  --output "$WORK/qualification-fresh" --jobs 8
\`\`\`

Un dossier de sortie neuf est requis. Les archives minces sont vérifiées
par leurs membres et restent liées au dossier de build ; ne pas les exporter
seules comme SDK. Le script impose des fournisseurs pour **tous** les imports,
y compris faibles. Il ne lance jamais l'ELF cible.

## 🧪 Vérifications et suite

La preuve [JSON](evidence/kodi-mesa-offscreen.json) identifie les SHA testés,
les archives, les membres et les imports de la sonde ELF64 PIE. Les tests hôte
de probes/graphics utilisent Mesa hôte, pas le GPU PS4. La compilation initiale
a été suivie de corrections et reconstructions incrémentales ; la répétition
du lien ne constitue pas un second build indépendant depuis zéro.

Pas de fenêtre native, présentation VideoOut, paquet, exécution PS4 ou build
complet de Kodi qualifié par cette étape. La consommation CMake par Kodi,
le WSI natif et la qualification sur console restent à traiter dans #1 et
Nabouna32/Kodi-PS4#274, #237. Aucune régression historique à déduire de cette
seule qualification isolée.
