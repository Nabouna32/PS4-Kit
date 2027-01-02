# 🧵 Initialisation unique et clés POSIX par thread

> Version : 1.0 | Dernière mise à jour : 2027-01-02 09:37 (Europe/Paris)

## 📌 Résumé

Témoin autonome de primitives POSIX déclarées dans pthread.h, distinct du registre de destructeurs C++ testé dans #4/#29. Pas de modification du runtime ni des privilèges, aucune donnée personnelle.

## 🧪 Contrat du témoin

- Trois threads et le thread principal appellent chacun deux fois pthread_once. Le callback doit être exécuté une seule fois ; les appels réussis doivent observer son résultat.
- Une clé créée avec destructeur est initialement vide dans chaque thread. Chaque thread écrit et relit son propre objet.
- Le retour normal et pthread_exit déclenchent chacun exactement un destructeur ; effacer la valeur avant la sortie évite cet appel. La valeur du thread principal reste distincte.
- pthread_key_delete ne déclenche pas le destructeur d'une valeur encore associée ; aucun accès à la clé après suppression.
- Démarrage borné, nettoyage des threads effectivement créés et codes natifs visibles. Le banc hôte a une garde 10 s ; la garde de départ ne peut pas récupérer une primitive bloquée.

Références : [pthread_once](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_once.html), [pthread_key_create](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_key_create.html), [pthread_key_delete](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_key_delete.html). Les déclarations et liaisons ne prouvent pas la sémantique matérielle. Le lien du Kit utilise son wrapper existant pthread_once (type SDK de 4 octets) et pthread_create ; les clés, join et exit sont des imports natifs. Le témoin teste le contrat public, pas un appel direct à la primitive interne de la console. Deux sentinelles encadrent l’objet once sans lire son contenu.

## 📊 Vérifications hors console

SDK actif be020a3f6f4583c84e30488cad7a825d4827f80c, manifeste
43cdbd1fb5c9ca5c5c92e5fedf02bd6bc7bcb93c6532d6ad5ed2e15ad1315775 ;
LLVM 23.1.8, BUILD_ID bd0c0cf869e76fd0.

| Contrôle | Résultat |
|---|---|
| GCC 15.2 / Clang 23.1.8 avec UBSan | 🟢 Une initialisation, sentinelles intactes, 3 clés isolées, destructeurs 1/1/0 et principal 0 |
| CMake/CTest hôte Release | 🟢 1/1, 0,02 s |
| ELF Orbis Debug | 🟢 cfd69b0b446a2a868b8ad13cadaf9939144b0c250f36499e5aa4618fba80886d |
| ELF Orbis Release | 🟢 61d086ee40c48ec5aa46cb53fd1e9df68fa2d2585534edf6b2c2e0bb4ec7f8c0 |
| Contrat matériel | ⚪ À tester |

Huit références du fichier objet ; deux wrappers du Kit réellement liés
et six fonctions importées dans l'ELF, avec libkernel.so. Les tests hôte
exécutent POSIX hôte, pas le wrapper Orbis. Aucun PKG ni essai PS4.

## 🎮 Procédure future sur demande

1. Relever les lignes PTHREAD_ONCE_KEY BEGIN, ONCE, KEY pour les trois travailleurs et le principal, puis PTHREAD_ONCE_KEY END.
2. Attendre valid=1 ; en cas de blocage, recueillir le dernier marqueur et ne pas relancer en boucle.
3. Mettre à jour [#1054](https://github.com/Nabouna32/PS4-Kit/issues/1054) et la grille des essais, sans prétendre une qualification matérielle avant résultat réel.
