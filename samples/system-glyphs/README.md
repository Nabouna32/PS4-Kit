# 🎮 Glyphes de la police système

Sonde de disponibilité (#972), pas un nouveau jeu de pictogrammes. Le chargement FreeType en lecture seule tente SST-Roman déjà installé, sans extraction, copie ou accès privilégié. Le journal rapporte quatre symboles Unicode et 32 candidats PUA ; ni leurs indices ni leurs tailles ne prouvent l'identité des boutons.

## 🧪 Vérifications

- Hôte Linux, FreeType système, ASan/UBSan : quatre symboles rendus, zéro candidat PUA dans DejaVu Sans ; chemin absent : erreur explicite et code 2.
- Debug et Release compilés avec SDK e8609f5 et FreeType 2.15.0 autonome existant, sans reconstruction du fournisseur. ELF Debug SHA-256 15e9af2a1dfb2267e10f488d81f0d0f7696537d9911e56af6cd1af04d97906df ; Release e35ce8bc4519385c9c8a7f6f6fd82e8ce79b74c3edb26bb48985209ac591879e.
- ⚪ Matériel : non testé. Journal Debug uniquement ; « unavailable » est un résultat, pas une invitation à changer les droits. Si des candidats sont présents, les identifier à l'écran avant de les intégrer à une application.

Suivi : [grille matérielle](../../docs/a-tester.md) ; [issue #972](https://github.com/Nabouna32/PS4-Kit/issues/972).
