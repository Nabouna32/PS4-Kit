// SPDX-License-Identifier: GPL-2.0-or-later
#include "ps4-kit-avc-gpl/OrbisAvcDecoder.h"
#include <cassert>

using Decoder = OrbisAvcDecoder;
using Result = Decoder::Result;

#ifndef SIMULATE_VD2
// Contrôle de lien uniquement. Aucun appel du décodeur dans main.
Result Submit(Decoder& decoder, Ps4KitVd2Input* input, Decoder::Plane y,
              Decoder::Plane uv, int64_t& pts)
{
  return decoder.Step(input, y, uv, pts);
}
int main() {}
#else
static int mode, calls, syncs;
static void* first;

extern "C" int sceVideodec2Decode(void*, Ps4KitVd2Input*, Ps4KitVd2Frame* f,
                                  Ps4KitVd2Picture* p)
{
  assert(f->size == sizeof(*f) && p->size == sizeof(*p));
  f->accepted = mode != 5;
  if (++calls == 1)
  {
    first = f->base;
    return 0;
  }
  p->base = mode == 1 ? static_cast<void*>(&calls) : first;
  p->valid = p->count = 1;
  p->codec = PS4_KIT_VD2_AVC;
  p->width = 2;
  p->height = p->pitch = 4;
  p->bytes = mode == 2 ? 23 : 24;
  return 0;
}

extern "C" int sceVideodec2Flush(void* h, Ps4KitVd2Frame* f, Ps4KitVd2Picture* p)
{
  if (calls == 2 && mode != 6)
    return 0;
  return sceVideodec2Decode(h, nullptr, f, p);
}

extern "C" int sceVideodec2GetPictureInfo(const Ps4KitVd2Picture*, Ps4KitVd2AvcInfo* info,
                                          Ps4KitVd2AvcInfo*)
{
  assert(syncs == 2);
  info->valid = mode != 3;
  info->pts = 90000;
  return 0;
}

int main()
{
  for (mode = 0; mode <= 6; ++mode)
  {
    calls = syncs = 0;
    uint8_t pool[128]{}, y[4]{}, uv[2]{}, data[1]{};
    pool[5] = 77;
    pool[17] = 99;
    auto sync = [](Decoder::Buffer b) {
      assert(b.data() == first && b.size() == 32);
      return ++syncs != 2 || mode != 4;
    };
    Decoder decoder(&calls, pool, 32, 24, 2, 2, 4, sync);
    Ps4KitVd2Input input{sizeof(input), data, 1, 41, 40, 0};
    int64_t pts = -1;
    auto step = [&](Ps4KitVd2Input* in) { return decoder.Step(in, {y, 2}, {uv, 2}, pts); };
    assert(step(&input) == Result::NeedInput && pts == -1);
    if (mode == 0 || mode == 6)
    {
      assert(step(nullptr) == Result::Picture && pts == 90000 && y[3] == 77 && uv[1] == 99);
      const auto expected = mode == 6 ? Result::Error : Result::End;
      assert(step(nullptr) == expected && step(nullptr) == expected && syncs == 2);
    }
    else
    {
      assert(step(&input) == Result::Error && pts == -1);
      assert(step(nullptr) == Result::Error && calls == 2);
      assert(syncs == ((mode == 3 || mode == 4) ? 2 : 0));
    }
  }
}
#endif
