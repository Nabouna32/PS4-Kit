// SPDX-License-Identifier: MIT
#include <meshoptimizer.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "meshoptimizer check: %s\n", #x); return 1; } } while (0)

static int triangle(const unsigned int* a, const unsigned int* b)
{
  for (size_t r = 0; r < 3; ++r)
    if (a[0] == b[r] && a[1] == b[(r+1)%3] && a[2] == b[(r+2)%3])
      return 1;
  return 0;
}

int main(void)
{
  const float vertices[6][3] = {{0,0,0},{1,0,0},{1,1,0},{0,0,0},{1,1,0},{0,1,0}};
  const unsigned int source[6] = {0,1,2,3,4,5};
  unsigned int remap[6], indices[6], optimized[6], decoded[6];
  float compact[4][3], restored[4][3];
  unsigned char buffer[8192];
  const size_t count = meshopt_generateVertexRemap(remap, source, 6, vertices, 6, sizeof(vertices[0]));
  CHECK(count == 4);
  meshopt_remapVertexBuffer(compact, vertices, 6, sizeof(vertices[0]), remap);
  meshopt_remapIndexBuffer(indices, source, 6, remap);
  for (size_t i = 0; i < 6; ++i)
  {
    CHECK(indices[i] < count);
    CHECK(memcmp(compact[indices[i]], vertices[i], sizeof(vertices[0])) == 0);
  }
  meshopt_optimizeVertexCache(optimized, indices, 6, count);
  CHECK((triangle(optimized, indices) && triangle(optimized+3, indices+3)) ||
        (triangle(optimized, indices+3) && triangle(optimized+3, indices)));
  CHECK(meshopt_encodeVertexBufferBound(count, sizeof(compact[0])) <= sizeof(buffer));
  size_t size = meshopt_encodeVertexBuffer(buffer, sizeof(buffer), compact, count, sizeof(compact[0]));
  CHECK(size > 0);
  CHECK(meshopt_decodeVertexBuffer(restored, count, sizeof(restored[0]), buffer, size) == 0);
  CHECK(memcmp(compact, restored, sizeof(compact)) == 0);
  CHECK(meshopt_encodeIndexSequenceBound(6, count) <= sizeof(buffer));
  size = meshopt_encodeIndexSequence(buffer, sizeof(buffer), optimized, 6);
  CHECK(size > 0);
  CHECK(meshopt_decodeIndexSequence(decoded, 6, sizeof(decoded[0]), buffer, size) == 0);
  CHECK(memcmp(decoded, optimized, sizeof(decoded)) == 0);
  CHECK(meshopt_encodeIndexBufferBound(6, count) <= sizeof(buffer));
  size = meshopt_encodeIndexBuffer(buffer, sizeof(buffer), optimized, 6);
  CHECK(size > 0);
  CHECK(meshopt_decodeIndexBuffer(decoded, 6, sizeof(decoded[0]), buffer, size) == 0);
  CHECK(triangle(decoded, optimized) && triangle(decoded+3, optimized+3));
  puts("meshoptimizer: 4 sommets, 2 triangles, codecs exacts");
  return 0;
}
