# 📡 Adhésion multicast IPv4

> Version : 1.0 | Dernière mise à jour : 2026-12-21 01:56 (Europe/Paris)

Cette sonde ouvre une socket UDP et rejoint le groupe local `239.255.0.42` sur l’interface choisie par le système. Elle quitte ensuite le groupe et ferme la socket. Le système peut émettre du trafic IGMP.

## 🔧 Compilation depuis la racine

Sur Linux avec Clang 22 et une interface multicast active,

```bash
clang-22 -std=gnu11 -Wall -Wextra -Werror samples/multicast-check/main.c -o multicast-check
./multicast-check
```

Pour Orbis avec le répertoire du SDK exporté dans `SDK`,

```bash
"$SDK/bin/ps4-kit-cc" -std=gnu11 -Wall -Wextra -Werror samples/multicast-check/main.c -o multicast-check.elf
```

## 🧪 Lecture du résultat

Sur stderr ou dans le journal noyau Orbis, chercher `multicast-check`. Attendre un descripteur positif ou nul pour `socket`, puis zéro pour `join`, `leave` et `close`. En cas de refus, relever l’étape et errno. La sonde sort avec le code 1 et omet le retrait si l’adhésion a échoué.

La liaison ELF seule ne qualifie aucune option réseau sur PS4. Même un succès sur cible laisse à tester la réception de datagrammes et la découverte de services.
