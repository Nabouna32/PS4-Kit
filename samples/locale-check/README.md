# 🌐 Sonde de conversions Unicode C11

> Version : 1.0 | Dernière mise à jour : 2027-01-02 03:34 (Europe/Paris)

## 📌 Résumé

Les en-têtes publics locale.h, wchar.h et uchar.h et les symboles
libc.a du Kit déclarent les conversions C11. La largeur ABI de
wchar_t Orbis est de 16 bits : un caractère supplémentaire ne peut
pas être représenté directement par ce type. La sonde distingue
la disponibilité réelle de la locale UTF-8 et les quatre conversions
C11 dédiées, sans modifier la locale globale.

## 🧪 Contrat du témoin

- Sauvegarder la locale du thread, installer C, vérifier ASCII et
  MB_CUR_MAX. Essayer explicitement C.UTF-8, C.utf8, puis en_US.UTF-8 ;
  afficher l'indisponibilité si aucune ne peut être activée.
- Dans la locale UTF-8, vérifier les octets et l'état pour A,
  U+00E9 (é) et U+0950 (ॐ) via mbrtowc et wcrtomb.
- Vérifier une saisie partielle, reprise de conversion, EILSEQ sur un
  octet invalide et récupération avec un état neuf.
- Vérifier U+1F600 via mbrtoc32/c32rtomb et la paire UTF-16
  D83D DE00 via mbrtoc16/c16rtomb, y compris le retour -3 sans
  nouvel octet consommé.
- Restaurer la locale du thread, libérer les objets créés uniquement
  quand l'état est restauré, et rendre un échec explicite.

Contrat : [WG14 N1570](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf)
§7.28/7.29, aucune modification du type wchar_t ni du runtime.
Les caractères de test sont synthétiques ; aucune lecture de données
personnelles, écriture de fichier, opération réseau ou changement de
droits. Une locale absente n'est pas considérée comme un résultat
positif. Une faute de conversion n'est pas une preuve d'absence
de toutes les fonctions Unicode.

## 📊 Vérifications locales

SDK actif dce5e0c4291e2d8de96ca624650631836ab0ddfe,
manifeste dfa8eadb665f849fc7fd0fa806ff3cd3798fbc56a0675c17b8ca01cbc2acbc16,
LLVM 23.1.8, BUILD_ID 9c3a8c38a2b7e690.

| Contrôle | Résultat |
|---|---|
| GCC 15.2 et Clang 23.1.8 hôte + UBSan | 🟢 ASCII, BMP, C16/32, état et restauration |
| CMake/CTest hôte Release | 🟢 |
| ELF Orbis Debug | 🟢 6344c55f16081b8d7c6c67fc7dd97f3fa071335b8aeea4c01909998416cc489b |
| ELF Orbis Release | 🟢 76e5332bf293a1cf439e9789a8cfe6da21740b6f36615945908239514aaf9155 |
| Conversion et disponibilité UTF-8 sur PS4 | ⚪ À tester |

Les huit fonctions newlocale/uselocale, mbrtowc/wcrtomb et
mbrtoc16/32/c16rtomb/c32rtomb sont liées par le SDK ; ce n'est pas
une preuve de fonctionnement sur la console. L'hôte C.UTF-8 passe
tous les cas ; wchar_t hôte 32 bits, char16_t 16 et char32_t 32.

## 🎮 Procédure future sur demande

1. Compiler la sonde Debug avec le SDK actif et BUILD_ID du source,
   conserver l'ELF exact. Aucun PKG généré automatiquement.
2. Sur demande de Benjamin, armer le journal puis lancer la sonde.
   Relever LOCALE BEGIN et la largeur des trois types, les locales
   disponibles, le résultat de chaque conversion, restore et END.
3. Attendre les lignes valid=1 ; si aucune locale UTF-8 n'est
   disponible, ou si une conversion/récupération échoue, noter le
   résultat exact sans relance en boucle ni contournement.
4. Mettre à jour [#1044](https://github.com/Nabouna32/PS4-Kit/issues/1044)
   et la [grille permanente](../../docs/a-tester.md) avec le candidat
   et le journal réels. Aucun test de privilèges.
