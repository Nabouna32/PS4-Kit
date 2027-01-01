# 🧭 Sonde d’informations système en lecture seule

> Version : 1.1 | Dernière mise à jour : 2027-01-01 13:39 (Europe/Paris)

## 📌 Résumé

Campagne actuelle : Benjamin rapporte le noyau et la température CPU accessibles ; lstat semble fonctionner et fstat reste à confirmer. Les observations négatives précédentes sont à requalifier. La sonde autonome #608 est complémentaire de [platform-check](../platform-check/README.md) et vise exclusivement les API ordinaires en lecture seule. Aucun changement de privilèges, parcours de MIB, donnée personnelle ni écriture de stockage.

## 🔎 Contrat à vérifier

| Champ | Mesure | État actuel |
|---|---|:---:|
| Noyau | uname, kern.ostype, kern.osrelease | ⚪ |
| CPU | hw.ncpu, dev.cpu.0.freq, dev.cpu.0.temperature, kern.cp_time | ⚪ |
| Stockage | stat/lstat/fstat sur son propre exécutable et contrôle ENOENT d'un nom absent ; identité et taille cohérentes | ⚪ |
| Volumes | Capacité de /app0 et /data ; présence USB 0–7 sans accès aux médias | ⚪ |

Les noms FreeBSD ne prouvent pas leur sémantique Orbis ([sysctl(3)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+11.0-RELEASE&query=sysctl&sektion=3), [cpufreq(4)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+15.2-RELEASE&query=cpufreq&sektion=4), [amdtemp(4)](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+14.3-RELEASE&query=amdtemp)). La température reste une valeur brute ; le symbole sceKernelGetCpuTemperature est présent dans les imports du SDK, mais son ABI et son unité ne sont pas encore qualifiées. Ne pas l'appeler par conjecture, ni assimiler la température CPU à celle du GPU. Le test d'un fichier régulier n'établit pas la sémantique d'un lien symbolique ou de fstatat.

## 🧪 Vérifications locales

SDK actif d950d45, LLVM 23.1.8, BUILD_ID 7b50b4a1282c4dfe.

| Contrôle | Résultat |
|---|---|
| Hôte ASan/UBSan | 🟢 20 cas |
| ELF Debug | 🟢 SHA-256 2478f68bdf8306856530b3f9fda1cc7aad5c1cecf7f662bc1d5afd5b229df41d |
| ELF Release | 🟢 SHA-256 4b68ea8a244661edef9479507c8eae6ed56758e3e92795070afccecdeaf1c80e |
| Matériel | ⚪ Attente de disponibilité sûre de la console |

## 🎮 Procédure console

- Utiliser Debug, préparer un paquet exact et coordonner le lancement ; armer klog avant l’exécution.
- Capturer SYSTEM BEGIN et les retours/tailles/validités de chaque lecture, jusqu'à SYSTEM END REPORTED_ONLY. Un END seul ne valide aucun champ.
- Reporter les champs réellement qualifiés dans la [grille du Kit](../../docs/a-tester.md) et [Kodi #936](https://github.com/Nabouna32/Kodi-PS4/issues/936). Les résultats historiques négatifs sont à requalifier, sans retrait de protections ni valeurs inventées.
