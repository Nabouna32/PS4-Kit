# 📦 Outillage hôte de packaging

> Version : 1.0 | Dernière mise à jour : 2026-12-31 19:47 (Europe/Paris)

## 📌 Périmètre qualifié

Le SDK expose des outils hôtes relocalisables de validation pour les applications du Kit. Ils ne remplacent pas le générateur PKG externe et ne contiennent aucun module système propriétaire, clé, code de signature, extraction de contenu protégé ou opération sur console.

| Outil | État | Périmètre |
|---|---|---|
| `ps4-kit package-check` | 🟢 Hôte | Stage runtime et inventaire GP4 ; obligatoire dans le packager commun |
| `ps4-kit sfo-info` | 🟢 Hôte | Lecture et vérification de métadonnées PSF ordinaires |
| Export relocalisable des contrôleurs | 🟡 Prévu | Scripts et verrou uniquement ; prochain export qualifié |
| Générateur PkgTool complet | ⚪ Externe | Non qualifié comme composant autonome de l'export ; suivi #448 |

## 🔎 Métadonnées SFO ordinaires

L'[upstream OpenOrbis/LibOrbisPkg](https://github.com/OpenOrbis/LibOrbisPkg) annonce une licence LGPL-3.0. Dernière référence vérifiée : [92a4e7f8e5914cb06b52ba3ae6b0675da438a051](https://github.com/OpenOrbis/LibOrbisPkg/tree/92a4e7f8e5914cb06b52ba3ae6b0675da438a051) (22/08/2026). Le format des métadonnées ordinaires est identifié dans [ParamSfo.cs](https://github.com/OpenOrbis/LibOrbisPkg/blob/92a4e7f8e5914cb06b52ba3ae6b0675da438a051/LibOrbisPkg/SFO/ParamSfo.cs), blob 5ba6872eb51233ee2dc672e9ff71f046b0e8e524. L'outil du Kit est une implémentation indépendante MIT, pas un port du code de protection de LibOrbisPkg.

Inspection d'un fichier de métadonnées original et déjà accessible, sans modification :

```sh
./ps4-kit sfo-info /chemin/param.sfo
```

Dans un futur export qualifié, le contrôleur relocalisable est `$SDK/bin/ps4-kit-sfo-info`. Le résultat JSON versionné indique format PSF 1.01, noms, types et valeurs UTF-8/entier ainsi que capacités des champs. Entrée plafond 1 Mio/1 024 champs ; champs dupliqués, plages chevauchantes, données invalides, formats enveloppés/non qualifiés, liens et fichiers spéciaux sont refusés. Aucun accès réseau, écriture, génération ni extraction de paquet.

## 🧪 Qualification

Les sept tests hôtes emploient uniquement des métadonnées synthétiques originales : UTF-8 multioctet/entier, refus format enveloppé, bornes/chevauchements, doublons, texte/type invalide, fichier spécial ou lien, commande relocalisée et refus d'une écriture. L'entrée reste identique octet pour octet. Aucune construction de PKG ni qualification console.

Le générateur externe n'est pas installé dans l'export par ces travaux. L'audit [#448](https://github.com/Nabouna32/PS4-Kit/issues/448) distingue l'utilitaire de métadonnées de la bibliothèque de traitement des paquets qui inclut des fonctions de protection. Les opérations de validation du runtime sont décrites dans [app-runtime.md](app-runtime.md). Pas de promotion de l'export avant sa qualification normale.
