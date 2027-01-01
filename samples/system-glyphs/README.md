# 🎮 Glyphes de la police système

## 📌 État actuel

La sonde ouvre PS4Icon.ttf en lecture normale, sans extraction de police ni changement d’accès. La version 01.04 affiche la planche 1920 × 1080 pendant 120 s. Klog rapporte 131 codes, 88 bitmaps non vides et READY. Benjamin a autorisé l’observation sur Chiaki, puis la session a été fermée. Les 132 indices et leurs formes observées sont consignés dans le [répertoire visuel](../../docs/system-glyphs.md).

Les symboles de commande individuels ne sont pas établis par cette charmap. Les glyphes absents ou non rendus ne sont pas inventés. Utiliser uniquement des ressources accessibles normalement ; « unavailable » est un résultat, pas une invitation à changer les droits.

## 🧪 Qualification

- 🟢 Hôte : planche EGL/GLES et pixels comparés avec DejaVu Sans libre ; 144 cases et borne vérifiées.
- 🟢 Debug et Release Orbis compilés avec le dernier SDK b803ca2, correctifs EGL et Zink liés via la cible CMake commune.
- 🟢 PS4 01.04 : READY et vraie image Chiaki confirmés, sous le contexte de test de Benjamin.
- ⚪ Identifier la source normale des glyphes individuels DualShock. Pas de correspondance arbitraire.

Preuves et détails des étapes antérieures : [issue #972](https://github.com/Nabouna32/PS4-Kit/issues/972) et [lien graphique commun #983](https://github.com/Nabouna32/PS4-Kit/pull/983).

## ⚠️ Régression 01.05 et candidat de retour

La sonde 01.05 a provoqué un plantage complet signalé le 01/01/2027 à 13:38. Aucune capture klog n’a établi la cause exacte. Le parcours de recherche simultanée de neuf polices et l’hypothèse U+F880–U+F8B6 sont retirés de la cible console. Ne pas relancer 01.05. Le candidat suivant reprend exclusivement le parcours PS4Icon de 01.04, déjà observé, avec jalons klog supplémentaires après initialisation FreeType, ouverture de la police, sélection de la charmap et libération des glyphes. Il reste à qualifier en réel ; ce retour ne démontre ni la cause du crash, ni l’existence de glyphes individuels.

- 🟢 Retour candidat : hôte DejaVu Sans, 144 cases, 142 rendues et pixels comparés, EGL READY ; SDK 9f4a0e6 Debug 02ab2fa278c868f7bd62dbcc48cea6705e73414c7352aff725841e255478b4c2, Release 0a136ffb8eec534524c9b1d96682d6f9a66d88351e8e12986aa69f81e58c21ec.
- ⚪ 01.06 : validation PS4 uniquement après disponibilité et capture coordonnée.
