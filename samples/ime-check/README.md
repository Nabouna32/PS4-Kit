# ⌨️ Dialogue IME Orbis

> Version : 1.0 | Dernière mise à jour : 2026-12-30 03:11 (Europe/Paris)

## 🧪 Qualification

Depuis la racine avec SDK, OPENORBIS, PKGTOOL et les outils LLVM et create-fself configurés, utiliser un répertoire B neuf.

```bash
mkdir -p "$B/stage/sce_sys"
gcc -Wall -Wextra -Werror -idirafter "$SDK/include" samples/ime-check/test.c -o "$B/test" && "$B/test"
cmake -G Ninja -S samples/ime-check -B "$B" -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake"
cmake --build "$B"
cp "$B/ime_check_eboot/eboot.bin" "$B/stage/"
cp samples/kit-test/sce_sys/icon0.png "$B/stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$B/stage" PIME00619 'Kit IME 01.00' 01.00 KITIME "$B/out"
```

Démarrer klog avant lancement. Valider « Café » intact puis annuler le second dialogue. Ne saisir aucune donnée personnelle. Attendre status 2 et result 0, end 0 puis 1, seedMismatch 0, deux term 0 et done 0. Un délai de 60 s limite chaque boucle. Term en cours de dialogue reste à vérifier. Les codes userInit et common sont diagnostiques, un service peut déjà être initialisé.

## 🔎 Choix techniques

[OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/blob/master/include/orbis/ImeDialog.h) déclare les fonctions. [Apollo](https://github.com/bucanero/apollo-ps4/blob/master/source/dialog.c) et [ezRemote](https://github.com/cy33hc/ps4-ezremote-client/blob/main/source/ime_dialog.cpp) utilisent des unités de 16 bits derrière les pointeurs wchar_t. Implémentation originale sans reprise de code. Le masque linguistique nul laisse le choix au système. Aucun module interne. Le test mesure la restitution du texte initial et la réouverture. La saisie modifiée, les langues et le masquage nécessitent des essais distincts.
