# 🎬 Auxiliaires AVC GPL facultatifs

> Licence : GPL-2.0-or-later (ce composant uniquement). Le SDK et le runtime MIT restent indépendants.

Contrat C++20 provenant du portage Kodi, sans dépendance à son moteur. Il complète `ps4-kit/avc_session.hpp` avec le contrôle Annex B/SPS, la rotation des groupes fermés, la propriété des surfaces, le drain et la copie NV12. L'interface ne qualifie ni HEVC ni VP9, ni entrée brute non validée.

Provenance exacte dans [source.json](source.json). Les deux tests dérivés de `toolchain/qa/test-avc-output.cpp` et `test-avc-decoder.cpp` du même commit ne changent que leurs chemins d'en-têtes.

Le composant est **optionnel**, non exposé par le SDK MIT par défaut. Les applications GPL compatibles peuvent choisir ce fournisseur explicitement. Les applications propriétaires ne doivent pas le lier sans examiner leurs obligations de licence. Aucun binaire propriétaire ou nouveau code de privilège.

La qualification hôte vérifie les surfaces, la vidange, les dates de sortie et les états d'erreur, ainsi que les imports Orbis. Elle ne démontre pas l'exécution réelle dans VLC. La migration Kodi ne doit retirer ses copies qu'après validation de ce fournisseur.
