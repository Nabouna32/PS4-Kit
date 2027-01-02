# 🌐 Répertoire iconv multimédia

> Version : 1.0 | Dernière mise à jour : 2027-01-02 09:57 (Europe/Paris)

## 📌 Résumé

Témoin standard de 41 encodages explicites de la liste TV VideoLAN [1254d0d](https://github.com/videolan/vlc-android/blob/1254d0d3737cf947b9eff849e014c9758e0b709d/application/resources/src/main/res/values/arrays.xml#L450-L538). Vecteurs originaux encodés et décodés sur iconv hôte ; ISO-2022-TW indisponible sur cet hôte, témoin ASCII limité s'il est accessible ailleurs. La valeur vide par défaut n'est pas un encodage explicite.

## 🧪 Contrat du témoin

- Ouverture de chaque convertisseur vers UTF-8 ; EINVAL distingue une conversion indisponible, autres erreurs explicites.
- Conversion d'un texte non ASCII représentatif (octets exacts préparés avec iconv hôte), longueur et sentinelles de mémoire, fermeture.
- Cas UTF-8 invalide, incomplet et sortie saturée ; vérifier EILSEQ, EINVAL et E2BIG sans consommation.
- Le verdict global distingue erreurs et compte d'encodages absents. Une ouverture indisponible n'est jamais déclarée validée. Un seul vecteur positif ne prouve pas l'ensemble d'un jeu.
- Aucun accès externe ni changement du runtime, des privilèges ou des fichiers utilisateur.

## 📊 Vérifications hors console

SDK actif 8a76c8a80b7b3bf3f5133e9cc8945de717edb53a, manifeste
8b24b09602f4b83b5ddefafb1ce59881430198f1b32bf12690e3ff0b5d904449,
LLVM 23.1.8 et BUILD_ID 7a30f2fd45952ea3.

| Contrôle | Résultat |
|---|---|
| GCC 15.2 / Clang 23.1.8 UBSan hôte | 🟢 40 conversions non ASCII exactes, 1 indisponible (ISO-2022-TW), 0 invalide, 3 erreurs attendues |
| CMake/CTest hôte Release | 🟢 1/1 |
| ELF Orbis Debug | 🟢 95a84bd2e0434ee5767563628f2b05caa1b34ed27af9a8e2f3950ff983ce762d |
| ELF Orbis Release | 🟢 b0dfd9fb808dc269f90915342e3cadefc1db1c8c53ab2eba73ad1fdea0becae8 |
| Répertoire Orbis | ⚪ À tester |

Les trois symboles iconv_open, iconv, iconv_close sont réellement définis dans les deux ELF. Le témoin appelle le flush standard : Windows-1255 et Windows-1258 peuvent retarder le dernier caractère pour composer les signes diacritiques. Sans flush, le contrôle hôte aurait donné deux faux échecs. Aucun test matériel ni PKG.

## 🎮 Procédure future sur demande

Relever ICONV_REPERTOIRE BEGIN, chaque résultat ICONV et les trois contrôles ICONV_ERROR, puis END. Conserver les comptes exact/unavailable/invalid/ascii_only et les différences observées. Mettre à jour [#1056](https://github.com/Nabouna32/PS4-Kit/issues/1056) ; aucun essai réel revendiqué avant observation.
