# 🧭 Sonde d’informations système en lecture seule

> Version : 1.0 | Dernière mise à jour : 2026-12-30 07:34 (Europe/Paris)

## 📌 Résumé

Sonde autonome #608, complément du relevé firmware/NetCtl [platform-check](../platform-check/README.md). Six lectures `sysctlbyname` ordinaires et sans privilège supplémentaire, toutes bornées. Aucun parcours de MIB, écriture système, réseau, stockage utilisateur ni modification de Kodi.

## 🔎 Contrat à vérifier

| Champ | Contrat candidat FreeBSD | Preuve Orbis |
|---|---|---|
| `kern.ostype`, `kern.osrelease` | Chaînes non vides et terminées, ASCII imprimable | ⚪ |
| `hw.ncpu` | Entier positif, nombre de CPU rapporté | ⚪ |
| `dev.cpu.0.freq` | Entier, MHz sur FreeBSD | ⚪ |
| `dev.cpu.0.temperature` | Entier brut ; unité/sémantique Orbis inconnues | ⚪ |
| `kern.cp_time` | Cinq compteurs `long` non négatifs, un instantané brut | ⚪ |

Références : [sysctl(3), FreeBSD 11](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+11.0-RELEASE&query=sysctl&sektion=3), [sysctl(8), FreeBSD 15.2](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+15.2-RELEASE&query=sysctl&sektion=8), [cpufreq(4)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+15.2-RELEASE&query=cpufreq&sektion=4), [amdtemp(4)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+14.3-RELEASE&query=amdtemp) et [hz(9)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+14.2-RELEASE&query=hz&sektion=9). Le prototype de `sysctlbyname` est dans l’overlay libc du Kit actif. La présence d'un nom dans FreeBSD n'établit ni sa disponibilité ni son unité sur Orbis.

Le journal indique retour, errno, longueur et validité de chaque champ. Un échec ou une taille incohérente ne donne jamais une valeur fictive. Pour la température, ne pas convertir ni afficher des degrés avant qualification ; la sonde ne prétend pas mesurer le GPU. Les compteurs CPU ne suffisent pas à calculer une charge sans deux instants qualifiés. Le noyau et le firmware sont distincts.

## 🧪 Vérifications locales

SDK actif `1813019`, LLVM 23.1.8, source et CMake concaténés SHA-256 tronqué `9bdf76462e415e1c`. Reproduire sous garde disque dans un répertoire neuf et temporaire :

```bash
clang -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  samples/system-info-check/main.c -o "$B/system-info-host"
"$B/system-info-host"
cmake -S samples/system-info-check -B "$B/debug" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_ID=9bdf76462e415e1c
cmake --build "$B/debug"
```

| Contrôle | Résultat |
|---|---|
| Hôte ASan/UBSan | 🟢 20 cas (bornes, terminateur, caractères de contrôle, compteurs, valeurs négatives/vides) |
| ELF Debug | 🟢 786 888 octets ; SHA-256 `a7cf2f54aa74794b991837b265f77d11c4ae6badff7e4afd243bae801fb36a27` |
| ELF Release | 🟢 763 032 octets ; SHA-256 `7afc0e00067b92a87b6b0b2de0be936e7653bba8a34b0311ef92a07e0d28bc4a` |
| Matériel | ⚪ Non exécuté, aucun PKG ni transfert |

Debug importe `sysctlbyname` et `sceKernelDebugOutText`. Release importe `sysctlbyname` mais neutralise volontairement le journal par `__wrap_sceKernelDebugOutText` : **utiliser Debug pour le test réel**. Le contrôle Release démontre uniquement la liaison. SDK actif inchangé.

## 🎮 Procédure console

- [ ] Préparer un PKG de sonde Debug versionné, exact, et coordonner le lancement avec Benjamin (klog ciblé avant lancement).
- [ ] Attendre `SYSTEM BEGIN build=...`, six résultats, puis `SYSTEM END REPORTED_ONLY` ; noter les codes et tailles même en cas d'indisponibilité. Un END seul n'est pas un succès de chaque lecture.
- [ ] Comparer les noms/versions aux informations système et à la preuve firmware déjà obtenue. Conserver les valeurs brutes des autres champs sans interprétation prématurée.
- [ ] Reporter uniquement les résultats utiles dans la [grille permanente](../../docs/a-tester.md), puis promouvoir les champs effectivement qualifiés en API générique avant consommation Kodi (#936). Aucun échec ne justifie une élévation de privilèges.
