// SPDX-License-Identifier: MIT
#include <crossguid/guid.hpp>
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <system_error>

static unsigned calls = 0;
extern "C" int __wrap_getentropy(void*, size_t size)
{
  assert(size == 16);
  ++calls;
  errno = EIO;
  return -1;
}

int main()
{
  try
  {
    (void)xg::newGuid();
    assert(false && "Un UUID ne doit jamais être retourné en cas de panne d'entropie");
  }
  catch (const std::system_error& error)
  {
    assert(error.code().value() == EIO && calls == 1);
    std::puts("CrossGUID: panne d'entropie explicite, aucun UUID, aucune reprise PASS");
  }
}
