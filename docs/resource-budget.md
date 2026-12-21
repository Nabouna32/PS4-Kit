# 🔬 CPU, mémoire et E/S (#224)

> Version : 1.0 | Dernière mise à jour : 2026-12-21 10:37 (Europe/Paris)

## 📌 Résumé
Conserver pthread et les horloges monotones. Le contrat stat et LLVM de #33 ne donne aucune garantie de débit. Aucun réglage global de tas, priorité ou pile imposé aux applications.

## 🧪 Mesures
Lancer `bash toolchain/check-runtime.sh CHEMIN_ABSOLU_SDK`. Sur hôte, CLOCK_MONOTONIC mesure le délai arrêt coopératif → join et la lecture de 256 blocs de 4 Kio en cache, séquentielle puis permutée. Débit en Mio/s = 1 000 000 / durée en µs si positive. Un délai externe borne le test à 10 s. Arène simulée pleine, quatre pages libres isolées sur huit, refus de deux pages contiguës puis récupération des huit après join. Aucun épuisement système provoqué.

## 🧭 Frontières
Le même scénario pthread est lié pour Orbis avec sceKernelGetProcessTime, sans E/S ni exécution. La mémoire directe exige allocation, mappage, démappage et restitution distincts. La mémoire flexible dépend du budget du processus. Ne pas déduire le disponible de sceKernelGetDirectMemorySize. RTC sert à la date civile. Fiber et Ult concernent l’ordonnancement, Fios2 les E/S. En-têtes présents dans 0b58abe, aucune bibliothèque dédiée de ces quatre services dans cet export. Les prototypes incomplets ne suffisent pas.

## ⏳ Console
Après accord, comparer sur chaque modèle les deux horloges, latences et débits à charge identique, trous et restitution en mémoire directe et flexible avec plafond explicite. Relever modèle, firmware et budgets mesurés. Limites inconnues à ce stade.
