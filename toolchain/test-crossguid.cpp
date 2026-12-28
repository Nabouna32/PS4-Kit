// SPDX-License-Identifier: MIT
#include <crossguid/guid.hpp>
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

int main()
{
  std::set<std::string> seen;
  for (int i = 0; i < 1024; ++i)
  {
    const auto guid = xg::newGuid();
    const auto& bytes = guid.bytes();
    const auto text = guid.str();
    assert(guid.isValid());
    assert((bytes[6] & 0xf0) == 0x40);
    assert((bytes[8] & 0xc0) == 0x80);
    assert(text.size() == 36 && text[8] == '-' && text[13] == '-' &&
           text[18] == '-' && text[23] == '-');
    assert(text.find_first_not_of("0123456789abcdef-") == std::string::npos);
    assert(xg::Guid(text) == guid);
    assert(seen.insert(text).second);
  }
  assert(!xg::Guid().isValid());
  // Ne jamais afficher les UUID réellement produits. Ce test ne mesure pas
  // la qualité de l'entropie ni la disponibilité sur console.
  std::puts("CrossGUID: 1024 UUID v4, variante, format, aller-retour et unicité observée PASS");
}
