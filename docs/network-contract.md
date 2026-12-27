# 🔬 Vérifier les contrats réseau hors console (#220)

> Version : 1.1 | Dernière mise à jour : 2026-12-27 13:28 (Europe/Paris)

## 📌 Résumé
Dans 0b58abe, Net fournit la couche réseau et NetCtl renseigne sur la connexion. Un lien actif ne garantit ni résolution DNS ni accès au service. Http et Ssl ont des en-têtes sans bibliothèques dédiées exportées. NetCtlV6 reste indisponible. Garder HTTP et TLS dans une pile portable avec validation du nom et de la chaîne.

## 🧪 Hôte
`python3 -B toolchain/test-network-contract.py` utilise Python 3 et OpenSSL 3 (essai local 3.14 et 3.5.5). Écoutes limitées au loopback. Adresses numériques via getaddrinfo sans requête DNS. Connexion IPv6 puis fermeture, HTTP et TLS en IPv4. Certificats temporaires, refus du mauvais nom, de la confiance absente et de l’expiration. Le client annule une requête bloquée et borne les délais.

## ⏳ Limites
Arrêt puis remplacement du serveur simulent une destination perdue et une reconnexion. Un vrai changement d’interface demande de relire NetCtl, résoudre à nouveau et rouvrir les sockets. DNS externe, IPv6 Orbis, accès entrant LAN et droits système restent inconnus. Le port UDP relève de #166.


## 🔐 Confiance PKCS#11 statique (qualification expérimentale)

Le témoin [p11-kit](../toolchain/test-p11kit-static.sh) valide la composition locale de deux cibles facultatives p11-kit 0.26.6 et trust, sans modifier le SDK exporté. Il applique un [patch borné](../toolchain/p11-kit-0.26.6-static.patch) aux [sources amont 0.26.6](https://github.com/p11-glue/p11-kit/releases/tag/0.26.6). L’archive et la notice COPYING (BSD à 3 clauses ; conserver également les notices des fichiers amont) sont contrôlées par SHA-256. Aucune source tierce ni binaire n'est distribué par le Kit. La version d'essai de libtasn1 est 4.21.0.

La nouvelle option Meson `ps4kit_static_trust` est désactivée par défaut ; seuls les deux nouveaux targets utilisent le macro dédié. Le module nommé exactement `ps4kit:trust` passe par le gestionnaire amont, sa configuration de confiance et son cycle d’initialisation/finalisation géré. Les autres chemins conservent le comportement amont ; un identifiant statique inconnu ou une adresse de serveur sur le module statique est refusé. L’entrée trust est nommée distinctement de C_GetFunctionList ; seul le constructeur du proxy initialise l’état commun. Le lien du témoin conserve explicitement ce constructeur.

Préparer un export SDK vérifié, l’archive officielle p11-kit, deux préfixes distincts libtasn1 4.21.0 (hôte et Orbis, archive statique et pkg-config), Meson, Ninja, OpenSSL, patch, Clang/LLVM 22, asn1Parser et create-fself hôtes dans PATH.

```bash
bash toolchain/test-p11kit-static.sh "$SDK" "$P11_ARCHIVE" "$HOST_TASN1" "$ORBIS_TASN1"
```

Le test hôte crée des certificats synthétiques et un répertoire de configuration isolé. Il vérifie une ancre présente, le certificat distinct absent, le refus des identifiants/configurations invalides et d’une politique non approuvée, ainsi que l’indépendance des deux handles gérés pendant deux cycles. Il construit les bibliothèques et consommateurs C/C++20 Debug et Release pour Orbis, vérifie les symboles et les quatre OELF, sans exécuter sur console. Les fichiers temporaires et certificats synthétiques ne sont pas redistribués.

> [!WARNING]
> Le témoin utilise les closures statiques amont avec libffi désactivée. Ni serveur/remoting, ni authentification de pairs Unix, ni intégration GnuTLS, ni validation d’une chaîne TLS réelle ne sont qualifiés. Aucun succès TLS n’est simulé. Le prochain lot doit qualifier libffi, le chargement effectif des ancres et les refus TLS sur les versions verrouillées. Voir [#328](https://github.com/Nabouna32/PS4-Kit/issues/328).
