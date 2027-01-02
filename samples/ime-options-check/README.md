# ⌨️ Sonde des options IME natives

> Version : 1.0 | Dernière mise à jour : 2027-01-02 08:46 (Europe/Paris)

## 📌 Résumé

Trois dialogues ordinaires du clavier système : mode numérique,
mode URL et libellé de recherche. Le témoin utilise la cible publique
PS4Kit::Ime et les options typées #1052, sans changer l'initialisation
du système ni les privilèges. Aucune connexion réseau, ni texte saisi
ou identifiant utilisateur journalisé.

## 🧪 Vérifications locales

SDK actif 34ca36758459e1d5a3125f05ef2398fb97686651,
manifeste 9439581930b320820d5ed7a6d8b673a633851bd52831a43407d37d282de667cb,
LLVM 23.1.8, BUILD_ID 5e97c6f5baac69a8.

| Contrôle | Résultat |
|---|---|
| GCC/Clang ASan/UBSan, en-têtes SDK et doubles d'API | 🟢 Cycle historique, options, limites UTF-16, refus avant ouverture et retour trop long |
| ELF Orbis Debug, en-tête candidat attesté | 🟢 62f84b4b80d21836a169aa97456af0b19fc2b6d2e2e983ee318a15962587dbb9 |
| ELF Orbis Release, en-tête candidat attesté | 🟢 d88182c28c22462caf6a7bdf250f73eebc91b5f9613876c9603ca88a389f3a3b |
| Comportement des modes sur console | ⚪ À tester |

Les liaisons D/R utilisent les bibliothèques IME, CommonDialog,
Sysmodule et UserService déjà exportées. Les doubles de déclaration
CI ne constituent pas une preuve d'ABI native. Aucun PKG ni essai PS4.

## 🎮 Procédure future sur demande

1. Compiler la sonde Debug avec l'export actuel du Kit et BUILD_ID.
2. Sur demande explicite, ouvrir le dialogue numérique et essayer de
   saisir **-3.5** à partir de 0. Si le signe ou séparateur décimal n'est
   pas proposé, annuler ; ne pas prétendre que le mode NUMBER le permet.
3. Dans le dialogue URL, compléter la valeur synthétique
   **https://example.invalid/**, valider. Aucun accès réseau n'est effectué.
4. Dans le dialogue Recherche, écrire **Test**, valider et observer le
   libellé de validation. Le témoin compare uniquement la saisie
   aux trois valeurs publiques de test.
5. Conserver les lignes BEGIN, outcome, match et END (aucun texte
   saisi ni identité). Chaque dialogue a une garde 90 secondes ;
   en cas d'échec natif, éviter les relances.
6. Mettre à jour [#1052](https://github.com/Nabouna32/PS4-Kit/issues/1052)
   et [la grille](../../docs/a-tester.md) avec le candidat et le journal réels.
