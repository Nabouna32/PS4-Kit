# Diagnostic cURL / FD Orbis (#599)

Sonde autonome : deux pipes indépendants (`pipe` puis `pipe2`), lecture des
indicateurs FD et non-blocage, contrat Kit exact puis initialisation cURL
8.22 et destruction. Aucun serveur, URL, émission réseau ou fichier
utilisateur. Aucun accès à une console sans session expressément autorisée.

La sortie `#599 BEGIN` identifie le build. Sur Orbis, les mêmes lignes sont écrites et immédiatement vidées dans le journal neuf `/data/ps4-kit/fd599-<BUILD_ID>.log` en plus de klog ; la sonde ne remplace jamais un fichier existant. Un échec de création, écriture ou fermeture est signalé indépendamment du diagnostic. Récupérer uniquement ce fichier de test, vérifier les marqueurs BEGIN/END et ne pas relancer le même build pour obtenir un nouveau fichier. Les lignes `fcntl` donnent les
codes de retour et errno ; les deux extrémités sont vérifiées séparément.
`#599 END` distingue les trois résultats. Un retour 0 de pipe2 sans les
deux indicateurs vérifiés n'est pas un succès. La sonde n'effectue ni
lecture ni écriture bloquante. Sur Orbis uniquement, les tests complémentaires comparent les résultats POSIX et les codes bruts de `sceKernelFcntl` GETFD/SETFD sur un pipe, le fichier de diagnostic et un socket neuf non connecté. Aucun appel réseau distant, aucune substitution implicite.

Le fournisseur cURL et ses dépendances sont les préfixes attestés du Kit
(voir [contrat réseau](../../docs/network-contract.md)). La sonde est
compilable en hôte et en Debug/Release Orbis ; aucun résultat cible n'est
déduit de la compilation.

## Compilation reproductible

Utiliser les variables `SDK`, `CURL_PREFIX`, `OPENSSL_PREFIX`, `ZSTD_PREFIX`,
`BROTLI_PREFIX`, `NGHTTP2_PREFIX` et `IDNA_PREFIX` pointant sur les préfixes
qualifiés du même profil. En Debug Orbis :

```bash
ID=$(cat samples/curl-fd-check/{main.c,CMakeLists.txt} "$SDK/sdk-manifest.json" | sha256sum | cut -c1-16)
cmake -G Ninja -S samples/curl-fd-check -B build/curl-fd-check \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_ID="$ID" -DCURL_PREFIX="$CURL_PREFIX" \
  -DCURL_OPENSSL_PREFIX="$OPENSSL_PREFIX" -DCURL_ZSTD_PREFIX="$ZSTD_PREFIX" \
  -DCURL_BROTLI_PREFIX="$BROTLI_PREFIX" -DCURL_NGHTTP2_PREFIX="$NGHTTP2_PREFIX" \
  -DCURL_IDNA_PREFIX="$IDNA_PREFIX" -DCURL_ZLIB_LIBRARY="$SDK/lib/libz.a" \
  -DCURL_ZLIB_INCLUDE="$SDK/include"
cmake --build build/curl-fd-check
```

Qualification 2026-12-29 21:59 (Europe/Paris), build `1221a092426f953c`,
SDK d0dc74a, LLVM 23.1.8 et cURL Kit 8.22 : host résultat 0/0/0,
Debug et Release OELF conformes. SHA-256 OELF D
`f0cc273d21980113c4619d62d01970b88c44e322a5ece903cecbae280bb761de`, R
`c6e823bba6fcd237a6256cbd92adca194c18bbfc45418ef8cef255de857d733c`.
Exécution PS4 ⚪ ; aucun paquet ni transfert à ce stade.
