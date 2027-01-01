# 🎮 Glyphes de la police système

La version 01.00 a tenté SST-Roman sans extraction, copie ou accès privilégié : sur PS4, ouverture réussie mais aucun des 36 symboles candidats présent (01/01 12:36). La version suivante tente PS4Icon.ttf, police d’icônes système dont le chemin est référencé dans [une application publique](https://github.com/RafaelNGP/psbox-cloud-gaming/blob/71b7f1e16d7a80f04803c7671470514a5c0d9387/src/app/shell_ps4.cpp#L99-L102). La charmap est parcourue en lecture seule (8192 codes maximum, 128 privés et 16 autres rapportés), Unicode ou MS_SYMBOL explicitement identifié ; aucune copie de glyphes. Les noms et les tailles ne prouvent pas seuls leur identité visuelle.

## 🧪 Vérifications

- Hôte Linux, FreeType système, ASan/UBSan : quatre symboles rendus, zéro candidat PUA dans DejaVu Sans ; chemin absent : erreur explicite et code 2.
- Debug et Release compilés avec SDK e8609f5 et FreeType 2.15.0 autonome existant, sans reconstruction du fournisseur. ELF Debug SHA-256 15e9af2a1dfb2267e10f488d81f0d0f7696537d9911e56af6cd1af04d97906df ; Release e35ce8bc4519385c9c8a7f6f6fd82e8ce79b74c3edb26bb48985209ac591879e.
- 🟢 Matériel 01.00 : ouverture normale SST réussie, 36 candidats absents. ⚪ Nouvelle version PS4Icon : non testée. Journal Debug uniquement ; « unavailable » est un résultat, pas une invitation à changer les droits. Identifier visuellement les glyphes avant intégration.

Suivi : [grille matérielle](../../docs/a-tester.md) ; [issue #972](https://github.com/Nabouna32/PS4-Kit/issues/972).

**01.01** : hôte ASan/UBSan, 5 918 codes parcourus dans DejaVu Sans, 96 PUA rapportés et 16 autres, borne et fichier absent vérifiés. Debug et Release avec SDK b77de1d, même FreeType autonome, ELF D c3ca7a15982f02e16b152153f1d163ba5131e41ce97ff501ed01ba0c152a8df5 / R 6bc50a75c792c89d97c98a087ad3416c17126d06c36e348c83a063944ebd0e5e. Matériel 01.01 encore non testé.

**01.02 — planche visuelle** : ouvert sur PS4 via la police native PS4Icon (aucun fichier police ni bitmap exporté), 144 cases maximum, chaque code Unicode et index visibles et rapportés, glyphe 0 non mappé séparé si place. Le tableau reste affiché 120 s. Hôte : DejaVu Sans libre, 144 cases, limite signalée, 142 rendus non vides, pixels EGL/GLES comparés au tampon CPU. Debug et Release avec SDK 40e293a, ELF D 94714293c7d9355473635bcf8c5031e5d3c29089711eabdf00bbd2d3ec2954a9 / R 83aaca6557e290b0a9c87c1c1d148df0a6279a45083490cd2f6d45f730daa45f. Aucun essai visuel matériel encore.

**01.02 — matériel (01/01 13:02)** : 131 codes et 88 bitmaps non vides, sans tronquage ; sortie avant READY, affichage indisponible. Aucun glyphier visuel validé. La version suivante reproduit l’ordre EGL de VLC (contexte puis surface) et indique la phase exacte d’échec ; elle ne change pas les accès système.
