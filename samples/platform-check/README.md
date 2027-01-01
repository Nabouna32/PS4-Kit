# 🧪 Vérification plateforme : UDP et fichiers

> Version : 1.1 | Dernière mise à jour : 2027-01-01 13:45 (Europe/Paris)

## 📌 Résumé

Campagne de requalification des anciens échecs (#609, [Kodi #1195](https://github.com/Nabouna32/Kodi-PS4/issues/1195)). Le témoin relève la version firmware rapportée, l'interface et les opérations UDP ordinaires. Il ne révèle ni adresse IP ni MAC. L’observation de la découverte UPnP reste acquise ; les autres parcours UDP doivent être mesurés séparément.

## 🎯 Essais

| Parcours | Contrôle | État actuel |
|---|---|---|
| Interface | NetCtl, getifaddrs et SIOCGIFCONF ; aucune IP publiée | ⚪ |
| UDP bind | port automatique, 1900, 5353 et 55353 ; longueur sockaddr_in native renseignée, fermeture | ⚪ |
| UDP loopback | huit octets de test, attente bornée 1 s, contenu reçu exact | ⚪ |
| Multicast | configuration interface et TTL, aucune transmission LAN | ⚪ |
| stat / lstat / fstat | fichier synthétique neuf, même taille exacte, type, absence de substitution | ⚪ |
| Liens | lien synthétique, stat régulier/lstat lien, readlink exact, refus O_NOFOLLOW | ⚪ |
| Capacité brute | statvfs sur /data, /user, /app0 ; distinct des wrappers volumes du Kit | ⚪ |

Le test fichiers crée uniquement un répertoire temporaire inédit sous /data (sur hôte /tmp), un fichier de neuf octets et un lien relatif vers ce fichier. Il enlève seulement ses propres entrées, puis son répertoire ; tout refus ou échec de nettoyage est visible. Aucun accès aux médias ou profils personnels, aucune élévation de privilèges. Le test multicast ne joint pas de groupe et n’annonce aucun service.

Le journal est uniquement klog en Debug, sans fichier permanent et sans conflit avec d’anciennes traces. END signifie que les contrôles ont été exécutés, pas que chaque API réussit. Les anciennes preuves par version restent dans [#609](https://github.com/Nabouna32/PS4-Kit/issues/609) / [Kodi #942](https://github.com/Nabouna32/Kodi-PS4/issues/942).

## 🔧 Vérifications locales

SDK actif d950d45, LLVM 23.1.8, BUILD_ID 6483afee2c97c4c2. Hôte ASan/UBSan : boucle UDP exacte, multicast options, fichier et lien synthétiques, O_NOFOLLOW et nettoyage réussis.

- ELF Debug SHA-256 : 07f45ec6d69f96cfcdad2e930fdd49066283b4a692e988b0ef1c488109be8036.
- ELF Release SHA-256 : c1a78aeeeaa15c6993b1920d1173b67d32e45d88e3a95d27f7d69b26a17ea8dc.
- PS4 : ⚪ à requalifier après disponibilité explicite de la console. Lancer uniquement le candidat exact Debug, klog armé et sur autorisation.
