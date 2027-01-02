# 🧵 Initialisation unique et clés POSIX par thread

> Version : 1.0 | Dernière mise à jour : 2027-01-02 09:35 (Europe/Paris)

## 📌 Résumé

Témoin autonome de primitives POSIX déclarées dans pthread.h, distinct du registre de destructeurs C++ testé dans #4/#29. Pas de modification du runtime ni des privilèges, aucune donnée personnelle.

## 🧪 Contrat du témoin

- Trois threads et le thread principal appellent chacun deux fois pthread_once. Le callback doit être exécuté une seule fois ; les appels réussis doivent observer son résultat.
- Une clé créée avec destructeur est initialement vide dans chaque thread. Chaque thread écrit et relit son propre objet.
- Le retour normal et pthread_exit déclenchent chacun exactement un destructeur ; effacer la valeur avant la sortie évite cet appel. La valeur du thread principal reste distincte.
- pthread_key_delete ne déclenche pas le destructeur d'une valeur encore associée ; aucun accès à la clé après suppression.
- Démarrage borné, nettoyage des threads effectivement créés et codes natifs visibles. Le banc hôte a une garde 10 s ; la garde de départ ne peut pas récupérer une primitive bloquée.

Références : [pthread_once](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_once.html), [pthread_key_create](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_key_create.html), [pthread_key_delete](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_key_delete.html). Les déclarations et liaisons ne prouvent pas la sémantique matérielle.

## 🎮 Procédure future sur demande

1. Relever les lignes PTHREAD_ONCE_KEY BEGIN, ONCE, KEY pour les trois travailleurs et le principal, puis PTHREAD_ONCE_KEY END.
2. Attendre valid=1 ; en cas de blocage, recueillir le dernier marqueur et ne pas relancer en boucle.
3. Mettre à jour [#1054](https://github.com/Nabouna32/PS4-Kit/issues/1054) et la grille des essais, sans prétendre une qualification matérielle avant résultat réel.
