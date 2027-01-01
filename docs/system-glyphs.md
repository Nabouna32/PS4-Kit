# 🎮 Répertoire visuel PS4Icon

> Version : 1.1 | Dernière mise à jour : 2027-01-01 14:11 (Europe/Paris)

## 📌 État actuel

La sonde 01.04 (KFGY00001) a affiché la planche dans le contexte réel autorisé de Benjamin. Klog : 131 codes parcourus, 88 bitmaps rendus, zéro tronquage ; EGL ready et READY. Observation de la planche via Chiaki, puis session fermée. Il s’agit de descriptions visuelles, pas d’identifiants officiels ni de garanties de compatibilité tous firmwares. Aucun fichier de police, dessin ni image système redistribué. Le rendu repose sur une ouverture normale de PS4Icon.ttf ; un refus reste un refus.

**Important pour les manettes** : U+F87F représente les quatre symboles groupés ; U+F8B7 représente la croix directionnelle groupée. Aucune correspondance individuelle Croix/Rond/Carré/Triangle, L1/R1/L2/R2 et OPTIONS n’a été observée dans cette charmap. Ne pas affecter arbitrairement un code à ces touches.

> [!WARNING]
> La 01.05 a provoqué un plantage complet signalé à 13:38 ; ne pas la relancer. La recherche de plusieurs polices est retirée du candidat suivant, qui reprend la 01.04 avec des jalons klog. La cause exacte demeure inconnue et la requalification réelle reste nécessaire. Voir la [sonde](../samples/system-glyphs/README.md).

## 🔌 Utiliser dans une application

Inclure ps4-kit/system_icons.h. Les constantes nomment uniquement les formes clairement reconnues ; la fonction ps4_kit_ps4icon_observed couvre les 88 codes rendus dans cette campagne et ps4_kit_ps4icon_utf8 encode un code recensé en UTF-8 sans substitution implicite. PS4_KIT_PS4ICON_PATH indique le chemin normal. Vérifier toujours le résultat de FT_New_Face et FT_Get_Char_Index sur la console. L’indice du glyphe n’est pas un contrat portable entre firmwares et aucun accès spécial n’est fourni.

## 📋 Codes et indices (132 glyphes)

🟢 Bitmap rendu et forme observée · ⚪ Aucun bitmap visible à la taille testée (absence visuelle, pas absence certaine de données internes).

| Indice | Code Unicode | État | Forme observée |
|---:|:---|:---:|---|
| 0 | non mappé | ⚪ | NOTDEF distinct, aucun bitmap visible |
| 1 | U+0000 | ⚪ | Aucun bitmap visible |
| 2 | U+0001 | ⚪ | Aucun bitmap visible |
| 3 | U+0020 | ⚪ | Aucun bitmap visible |
| 4 | U+0030 | ⚪ | Aucun bitmap visible |
| 5 | U+0031 | ⚪ | Aucun bitmap visible |
| 6 | U+0032 | ⚪ | Aucun bitmap visible |
| 7 | U+0033 | ⚪ | Aucun bitmap visible |
| 8 | U+0034 | ⚪ | Aucun bitmap visible |
| 9 | U+0035 | ⚪ | Aucun bitmap visible |
| 10 | U+0036 | ⚪ | Aucun bitmap visible |
| 11 | U+0037 | ⚪ | Aucun bitmap visible |
| 12 | U+0038 | ⚪ | Aucun bitmap visible |
| 13 | U+0039 | ⚪ | Aucun bitmap visible |
| 14 | U+0046 | ⚪ | Aucun bitmap visible |
| 15 | U+0050 | ⚪ | Aucun bitmap visible |
| 16 | U+0053 | ⚪ | Aucun bitmap visible |
| 17 | U+0056 | ⚪ | Aucun bitmap visible |
| 18 | U+005F | ⚪ | Aucun bitmap visible |
| 19 | U+0061 | ⚪ | Aucun bitmap visible |
| 20 | U+0062 | ⚪ | Aucun bitmap visible |
| 21 | U+0063 | ⚪ | Aucun bitmap visible |
| 22 | U+0064 | ⚪ | Aucun bitmap visible |
| 23 | U+0065 | ⚪ | Aucun bitmap visible |
| 24 | U+0066 | ⚪ | Aucun bitmap visible |
| 25 | U+0067 | ⚪ | Aucun bitmap visible |
| 26 | U+0068 | ⚪ | Aucun bitmap visible |
| 27 | U+0069 | ⚪ | Aucun bitmap visible |
| 28 | U+006A | ⚪ | Aucun bitmap visible |
| 29 | U+006B | ⚪ | Aucun bitmap visible |
| 30 | U+006C | ⚪ | Aucun bitmap visible |
| 31 | U+006D | ⚪ | Aucun bitmap visible |
| 32 | U+006E | ⚪ | Aucun bitmap visible |
| 33 | U+006F | ⚪ | Aucun bitmap visible |
| 34 | U+0070 | ⚪ | Aucun bitmap visible |
| 35 | U+0072 | ⚪ | Aucun bitmap visible |
| 36 | U+0073 | ⚪ | Aucun bitmap visible |
| 37 | U+0074 | ⚪ | Aucun bitmap visible |
| 38 | U+0075 | ⚪ | Aucun bitmap visible |
| 39 | U+0076 | ⚪ | Aucun bitmap visible |
| 40 | U+0077 | ⚪ | Aucun bitmap visible |
| 41 | U+0078 | ⚪ | Aucun bitmap visible |
| 42 | U+0079 | ⚪ | Aucun bitmap visible |
| 43 | U+EFAE | 🟢 | Microphone barré |
| 44 | U+EFDF | 🟢 | Cartouche PS5 |
| 45 | U+EFEB | 🟢 | Écran rectangulaire |
| 46 | U+EFEC | 🟢 | Quatre carrés pleins |
| 47 | U+EFED | 🟢 | Quatre carrés, plusieurs contours |
| 48 | U+EFEE | 🟢 | Grille rectangulaire à deux rangées |
| 49 | U+EFF0 | 🟢 | Macaron avec lettrage ÚJ |
| 50 | U+EFF2 | 🟢 | Macaron avec lettrage non latin |
| 51 | U+EFF4 | 🟢 | Macaron NOU |
| 52 | U+EFF6 | 🟢 | Macaron NEO |
| 53 | U+EFF8 | 🟢 | Macaron avec lettrage MOI |
| 54 | U+EFF9 | 🟢 | Casque audio |
| 55 | U+EFFA | 🟢 | Visière rectangulaire |
| 56 | U+EFFB | 🟢 | Visière dans un cadre |
| 57 | U+F861 | 🟢 | Téléphone portrait |
| 58 | U+F862 | 🟢 | Manette et signe plus |
| 59 | U+F863 | 🟢 | Arc pointillé et flèche |
| 60 | U+F864 | 🟢 | Arc pointillé et flèche opposée |
| 61 | U+F865 | 🟢 | Dossier |
| 62 | U+F866 | 🟢 | Pictogramme de blocs superposés et points |
| 63 | U+F867 | 🟢 | Punaise |
| 64 | U+F86B | 🟢 | Bulles de conversation |
| 65 | U+F86E | 🟢 | Bouton vidéo lecture (logo YouTube) |
| 66 | U+F86F | 🟢 | Lettre U stylisée |
| 67 | U+F870 | 🟢 | Logo Twitch |
| 68 | U+F871 | 🟢 | Téléviseur avec antenne |
| 69 | U+F872 | 🟢 | Carré avec d stylisé |
| 70 | U+F873 | 🟢 | Deux visages stylisés |
| 71 | U+F874 | 🟢 | Silhouette de manette |
| 72 | U+F875 | 🟢 | Cœur |
| 73 | U+F876 | 🟢 | Horloge |
| 74 | U+F877 | 🟢 | Deux flèches opposées |
| 75 | U+F878 | 🟢 | Étoile |
| 76 | U+F879 | 🟢 | Pictogramme de manette dans un cadre |
| 77 | U+F87A | 🟢 | Pictogramme de manette avec marques latérales |
| 78 | U+F87C | 🟢 | Deux appareils dans un cercle |
| 79 | U+F87D | 🟢 | Coche |
| 80 | U+F87F | 🟢 | Carré, triangle, croix et rond groupés |
| 81 | U+F8B7 | 🟢 | Croix directionnelle groupée |
| 82 | U+F8B8 | 🟢 | Triangle avertissement |
| 83 | U+F8BB | 🟢 | Trait oblique stylisé |
| 84 | U+F8BC | 🟢 | Logo PS2 |
| 85 | U+F8BD | 🟢 | Pellicule |
| 86 | U+F8BE | 🟢 | Image paysage |
| 87 | U+F8BF | 🟢 | Cadenas |
| 88 | U+F8C0 | 🟢 | Chiffre 0 |
| 89 | U+F8C1 | 🟢 | Chiffre 1 |
| 90 | U+F8C2 | 🟢 | Chiffre 2 |
| 91 | U+F8C3 | 🟢 | Chiffre 3 |
| 92 | U+F8C4 | 🟢 | Chiffre 4 |
| 93 | U+F8C5 | 🟢 | Chiffre 5 |
| 94 | U+F8C6 | 🟢 | Chiffre 6 |
| 95 | U+F8C7 | 🟢 | Chiffre 7 |
| 96 | U+F8C8 | 🟢 | Chiffre 8 |
| 97 | U+F8C9 | 🟢 | Chiffre 9 |
| 98 | U+F8CA | 🟢 | Deux-points |
| 99 | U+F8CB | 🟢 | Virgule |
| 100 | U+F8CC | 🟢 | Point |
| 101 | U+F8D0 | 🟢 | Batterie vide |
| 102 | U+F8D1 | 🟢 | Batterie, un segment |
| 103 | U+F8D2 | 🟢 | Batterie, deux segments |
| 104 | U+F8D3 | 🟢 | Batterie, trois segments |
| 105 | U+F8D5 | 🟢 | Haut-parleur et marque courte |
| 106 | U+F8D6 | 🟢 | Haut-parleur, onde |
| 107 | U+F8D7 | 🟢 | Haut-parleur, plusieurs ondes |
| 108 | U+F8DB | 🟢 | Ondes autour d’un centre pointillé |
| 109 | U+F8DC | 🟢 | Macaron NEW |
| 110 | U+F8DD | 🟢 | Bulle de conversation |
| 111 | U+F8DE | 🟢 | Pouce levé |
| 112 | U+F8DF | 🟢 | Silhouette utilisateur |
| 113 | U+F8E4 | 🟢 | Cartouche PS3 |
| 114 | U+F8E5 | 🟢 | Cartouche PS4 |
| 115 | U+F8E6 | 🟢 | Cartouche PS Vita |
| 116 | U+F8E9 | 🟢 | Haut-parleur sans onde |
| 117 | U+F8EA | 🟢 | Logo PlayStation |
| 118 | U+F8ED | 🟢 | Logo PS3 |
| 119 | U+F8EE | 🟢 | Logo PS4 |
| 120 | U+F8EF | 🟢 | Logo PSN |
| 121 | U+F8F0 | 🟢 | Logo PSP |
| 122 | U+F8F1 | 🟢 | Logo PS Vita |
| 123 | U+F8F2 | 🟢 | Macaron avec lettrage non latin |
| 124 | U+F8F3 | 🟢 | Macaron NEU |
| 125 | U+F8F4 | 🟢 | Macaron sans lettrage lisible |
| 126 | U+F8F5 | 🟢 | Macaron NY |
| 127 | U+F8F7 | 🟢 | Logo PlayStation dans un cercle |
| 128 | U+F8F8 | 🟢 | Cadenas avec logo PlayStation |
| 129 | U+F8F9 | 🟢 | Flèche vers croix |
| 130 | U+F8FE | 🟢 | Clavier et petite marque en haut à droite |
| 131 | U+F8FF | ⚪ | Aucun bitmap visible |

## 🧪 Vérification

- SHA-256 ELF Debug : e6cc27231905fe337584a1c2b8f4f6943765a28359b4e825fcef86628b62b946.
- PKG 01.04 : aa53f93a4879d216e641c63939460e4a54905e3bfe30db91dded0ba6fc1791e5 ; SDK b803ca2.
- Correctifs Mesa CMake communs : [#983](https://github.com/Nabouna32/PS4-Kit/pull/983) ; qualification visuelle [#972](https://github.com/Nabouna32/PS4-Kit/issues/972).
- Les détails de forme incertains sont décrits sans inventer leur fonction. Toute API publique de correspondance doit conserver ces limites.
