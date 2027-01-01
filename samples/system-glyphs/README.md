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
