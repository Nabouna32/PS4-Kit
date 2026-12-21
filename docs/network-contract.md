# 🔬 Vérifier les contrats réseau hors console (#220)

> Version : 1.0 | Dernière mise à jour : 2026-12-21 10:40 (Europe/Paris)

## 📌 Résumé
Dans 0b58abe, Net fournit la couche réseau et NetCtl renseigne sur la connexion. Un lien actif ne garantit ni résolution DNS ni accès au service. Http et Ssl ont des en-têtes sans bibliothèques dédiées exportées. NetCtlV6 reste indisponible. Garder HTTP et TLS dans une pile portable avec validation du nom et de la chaîne.

## 🧪 Hôte
`python3 -B toolchain/test-network-contract.py` utilise Python 3 et OpenSSL 3 (essai local 3.14 et 3.5.5). Écoutes limitées au loopback. Adresses numériques via getaddrinfo sans requête DNS. Connexion IPv6 puis fermeture, HTTP et TLS en IPv4. Certificats temporaires, refus du mauvais nom, de la confiance absente et de l’expiration. Le client annule une requête bloquée et borne les délais.

## ⏳ Limites
Arrêt puis remplacement du serveur simulent une destination perdue et une reconnexion. Un vrai changement d’interface demande de relire NetCtl, résoudre à nouveau et rouvrir les sockets. DNS externe, IPv6 Orbis, accès entrant LAN et droits système restent inconnus. Le port UDP relève de #166.
