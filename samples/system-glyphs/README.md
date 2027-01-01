# 🎮 Glyphes de la police système

La version 01.00 a tenté SST-Roman sans extraction, copie ou accès privilégié : sur PS4, ouverture réussie mais aucun des 36 symboles candidats présent (01/01 12:36). La version suivante tente PS4Icon.ttf, police d’icônes système dont le chemin est référencé dans [une application publique](https://github.com/RafaelNGP/psbox-cloud-gaming/blob/71b7f1e16d7a80f04803c7671470514a5c0d9387/src/app/shell_ps4.cpp#L99-L102). La charmap est parcourue en lecture seule (8192 codes maximum, 128 privés et 16 autres rapportés), Unicode ou MS_SYMBOL explicitement identifié ; aucune copie de glyphes. Les noms et les tailles ne prouvent pas seuls leur identité visuelle.

## 🧪 Vérifications

- Hôte Linux, FreeType système, ASan/UBSan : quatre symboles rendus, zéro candidat PUA dans DejaVu Sans ; chemin absent : erreur explicite et code 2.
- Debug et Release compilés avec SDK e8609f5 et FreeType 2.15.0 autonome existant, sans reconstruction du fournisseur. ELF Debug SHA-256 15e9af2a1dfb2267e10f488d81f0d0f7696537d9911e56af6cd1af04d97906df ; Release e35ce8bc4519385c9c8a7f6f6fd82e8ce79b74c3edb26bb48985209ac591879e.
- 🟢 Matériel 01.00 : ouverture normale SST réussie, 36 candidats absents. ⚪ Nouvelle version PS4Icon : non testée. Journal Debug uniquement ; « unavailable » est un résultat, pas une invitation à changer les droits. Identifier visuellement les glyphes avant intégration.

Suivi : [grille matérielle](../../docs/a-tester.md) ; [issue #972](https://github.com/Nabouna32/PS4-Kit/issues/972).

**01.01** : hôte ASan/UBSan, 5 918 codes parcourus dans DejaVu Sans, 96 PUA rapportés et 16 autres, borne et fichier absent vérifiés. Debug et Release avec SDK b77de1d, même FreeType autonome, ELF D c3ca7a15982f02e16b152153f1d163ba5131e41ce97ff501ed01ba0c152a8df5 / R 6bc50a75c792c89d97c98a087ad3416c17126d06c36e348c83a063944ebd0e5e. Matériel 01.01 encore non testé.
