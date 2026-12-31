// SPDX-License-Identifier: GPL-2.0-or-later
#include "ps4-kit-avc-gpl/OrbisAvcOutput.h"
#include "ps4-kit-avc-gpl/OrbisAvcSurfaces.h"
#include <cassert>
#include <vector>

using Output = OrbisAvcOutput;
using Result = Output::Result;

static void Sequence(int count, int duringDecode)
{
  Output out;
  const auto generation = out.Reset(320, 240);
  std::vector<uint8_t> y(336 * 240), uv(352 * 120);
  std::vector<uint8_t> dstY(324 * 240, 255), dstUV(328 * 120, 255);
  int64_t pts = -1;
  int pictures = 0;
  auto receive = [&] {
    const int64_t expected = 90000 + pictures * 3600;
    for (int row = 0; row < 240; ++row)
      y[row * 336 + 319] = row + pictures;
    uv[119 * 352 + 318] = 17;
    uv[119 * 352 + 319] = 31;
    Output::Frame frame{{y, 336}, {uv, 352}, expected, generation};
    assert(out.Copy(frame, {dstY, 324}, {dstUV, 328}, pts) == Result::Picture);
    uv[119 * 352 + 318] = 0;
    assert(pts == expected && dstUV[119 * 328 + 318] == 17 && dstUV[119 * 328 + 319] == 31);
    assert(dstUV[119 * 328 + 320] == 255);
    for (int row = 0; row < 240; ++row)
      assert(dstY[row * 324 + 319] == row + pictures && dstY[row * 324 + 320] == 255);
    ++pictures;
  };
  for (int packet = 0; packet < count; ++packet)
  {
    assert(out.Next() == Result::NeedInput);
    if (packet >= count - duringDecode)
      receive();
  }
  assert(pictures == duringDecode);
  while (pictures < count)
  {
    assert(out.Drain() == Result::Flush);
    receive();
    assert(out.Next() == Result::Flush);
  }
  assert(out.Finish(generation) == Result::End && out.Drain() == Result::End);
}

static void Surfaces()
{
  Output out;
  auto generation = out.Reset(2, 2);
  OrbisAvcSurfaces pool(4);
  OrbisAvcSurfaces::Ticket tickets[4]{};
  for (auto& ticket : tickets)
    ticket = pool.Reserve(generation).value();
  uint8_t src[4]{}, dst[4]{}, chroma[]{7, 8}, uv[2]{};
  int64_t pts = -1;
  int releases = 0;
  for (int i = 0; i < 7; ++i)
  {
    auto& ticket = tickets[i % 4];
    auto old = ticket;
    src[0] = i + 1;
    Output::Frame frame{{src, 2}, {chroma, 2}, i * 3600, generation};
    auto release = [&](size_t index) {
      assert(index == old.index && dst[0] == i + 1 && uv[1] == 8);
      if (i < 4)
        assert(!pool.Reserve(generation));
      src[0] = 0;
      ++releases;
      return true;
    };
    assert(pool.Complete(old, out, frame, {dst, 2}, {uv, 2}, pts, release) == Result::Picture);
    assert(dst[0] == i + 1 && pts == frame.pts);
    if (i < 4)
    {
      ticket = pool.Reserve(generation).value();
      assert(ticket.index == old.index && ticket.serial != old.serial);
    }
    assert(pool.Complete(old, out, frame, {dst, 2}, {uv, 2}, pts, release) == Result::Stale);
  }
  assert(releases == 7 && pool.CancelConfirmed(tickets[3]));
  assert(!pool.CancelConfirmed(tickets[3]));

  OrbisAvcSurfaces single(1);
  auto pending = single.Reserve(generation).value();
  Output::Frame frame{{src, 2}, {chroma, 2}, 42, generation};
  generation = out.Reset(2, 2);
  assert(!single.Reserve(generation));
  auto release = [&](size_t) { ++releases; return true; };
  assert(single.Complete(pending, out, frame, {dst, 2}, {uv, 2}, pts, release) == Result::Stale);
  assert(releases == 8 && dst[0] == 7);
  pending = single.Reserve(generation).value();
  assert(single.Complete(pending, out, frame, {dst, 2}, {uv, 2}, pts, release) == Result::Stale);
  assert(releases == 8 && !single.Reserve(generation));
  frame.generation = generation;
  assert(single.Complete(pending, out, frame, {dst, 2}, {uv, 1}, pts, release) == Result::Error);
  assert(releases == 9 && dst[0] == 7);
  frame.generation = out.Reset(2, 2);
  pending = single.Reserve(frame.generation).value();
  assert(single.Complete(pending, out, frame, {dst, 2}, {uv, 2}, pts,
                         [](size_t) { return false; }) == Result::Error);
  assert(!single.Reserve(frame.generation) && !single.CancelConfirmed(pending) && pts != 42);
}

// Ordre de présentation des mires A10 et A11 du Kit, sans décodage matériel.
static void Continuous(size_t width, size_t height, size_t storedHeight,
                       int groups, int length, int expectedReoffers, size_t expectedBytes)
{
  const size_t pixels = width * height;
  const size_t uvOffset = width * storedHeight;
  const size_t surfaceSize = uvOffset * 3 / 2;
  using Ticket = OrbisAvcSurfaces::Ticket;
  Output out;
  const auto generation = out.Reset(width, height);
  OrbisAvcSurfaces pool(4);
  std::vector<uint8_t> surfaces(4 * surfaceSize, 0xee);
  std::vector<uint8_t> copy(pixels * 3 / 2);
  const int count = groups * length;
  std::vector<Ticket> pending(count);
  std::vector<int64_t> timestamps(count);
  int reoffers = 0, releases = 0;
  size_t bytes = 0;
  for (int i = 0; i <= count; ++i)
  {
    auto offer = pool.Reserve(generation).value();
    assert(offer.index == static_cast<size_t>(i % 4));
    if (offer.serial > 1)
      ++reoffers;
    if (i < count)
    {
      const int local = i % length;
      const int position = !local ? i : (local % 2 ? i + 1 : i - 1);
      pending[position] = offer;
      timestamps[position] = 90000 + position * 3600;
      auto* base = surfaces.data() + offer.index * surfaceSize;
      std::memset(base, position % 251, pixels);
      std::memset(base + uvOffset, 255 - position % 251, pixels / 2);
    }
    else
    {
      assert(out.Drain() == Result::Flush);
      assert(pool.Retire(offer));
      assert(!pool.CancelConfirmed(offer));
    }
    if (!i)
      continue;

    const int position = i - 1;
    auto ticket = pending[position];
    auto* base = surfaces.data() + ticket.index * surfaceSize;
    const auto frame = Output::FromNV12({base, surfaceSize}, width, storedHeight,
                                        timestamps[position], generation);
    if (height == 1080)
      assert(frame.uv.bytes.data() == base + 2088960);
    int64_t pts = -1;
    auto release = [&](size_t index) {
      assert(index == ticket.index);
      assert(std::memcmp(copy.data(), base, pixels) == 0);
      assert(std::memcmp(copy.data() + pixels, base + uvOffset, pixels / 2) == 0);
      std::memset(base, 0xee, surfaceSize);
      ++releases;
      return true;
    };
    assert(pool.Complete(ticket, out, frame, {{copy.data(), pixels}, width},
                         {{copy.data() + pixels, pixels / 2}, width}, pts, release) == Result::Picture);
    assert(copy.front() == position % 251 && copy.back() == 255 - position % 251);
    assert(pts == 90000 + position * 3600);
    bytes += copy.size();
  }
  assert(out.Finish(generation) == Result::End);
  assert(reoffers == expectedReoffers && releases == count && bytes == expectedBytes);
  for (int i = 0; i < 3; ++i)
    assert(pool.Reserve(generation));
  assert(!pool.Reserve(generation));
}

static void InvalidLayout()
{
  Output out;
  OrbisAvcSurfaces pool(1);
  uint8_t src[12]{}, dst[6]{};
  auto reject = [&](size_t size, size_t stride, size_t rows) {
    const auto generation = out.Reset(2, 4);
    auto ticket = pool.Reserve(generation).value();
    auto frame = Output::FromNV12({src, size}, stride, rows, 123, generation);
    int64_t pts = -1;
    int returns = 0;
    uint8_t y[8]{42};
    assert(pool.Complete(ticket, out, frame, {y, 2}, {dst, 2}, pts,
                         [&](size_t) { ++returns; return true; }) == Result::Error);
    assert(returns == 1 && pts == -1 && y[0] == 42);
  };
  reject(12, 0, 4);
  reject(12, 2, SIZE_MAX - 1);
  reject(12, 2, 2);
  reject(12, 2, 5);
  reject(11, 2, 4);
}

static void OverlappingPlanes()
{
  Output out;
  std::vector<uint8_t> data{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  const auto original = data;
  auto bytes = std::span(data);
  int64_t pts = -1;
  OrbisAvcSurfaces pool(1);
  int returns = 0;
  auto copy = [&](size_t y, size_t uv) {
    auto frame = Output::FromNV12(bytes.first(6), 2, 2, 42, out.Reset(2, 2));
    auto ticket = pool.Reserve(frame.generation).value();
    return pool.Complete(ticket, out, frame, {bytes.subspan(y), 2}, {bytes.subspan(uv), 2},
                         pts, [&](size_t) { ++returns; return true; });
  };
  auto reject = [&](size_t y, size_t uv) {
    assert(copy(y, uv) == Result::Error);
    assert(out.Next() == Result::Error && pts == -1 && data == original);
  };
  reject(6, 9);  // Destination planes share one byte.
  reject(5, 10); // Y would overwrite the last source UV byte.
  reject(6, 3);  // UV would overwrite source Y.
  reject(1, 10);
  reject(6, 4);
  assert(copy(6, 10) == Result::Picture && pts == 42 && returns == 6);
  for (size_t i = 0; i < 6; ++i)
    assert(data[i] == original[i] && data[i + 6] == original[i]);
}

int main()
{
  Sequence(3, 0);
  Surfaces();
  InvalidLayout();
  OverlappingPlanes();
  Continuous(1920, 1080, 1088, 10, 51, 507, 1586304000);
  Continuous(1280, 720, 720, 1, 301, 298, 416102400);
  Continuous(1280, 720, 720, 10, 51, 507, 705024000);
  Sequence(7, 6);
  Output out;
  auto old = out.Reset(320, 240);
  out.Drain();
  auto current = out.Reset(2, 2);
  uint8_t src[]{1, 2, 3, 4}, dst[4]{}, uv[2]{};
  int64_t pts = -1;
  Output::Frame frame{{src, 2}, {src, 2}, 12, old};
  assert(out.Copy(frame, {dst, 2}, {uv, 2}, pts) == Result::Stale);
  assert(out.Finish(old) == Result::Stale && out.Next() == Result::NeedInput);
  frame.generation = current;
  assert(out.Copy(frame, {dst, 2}, {uv, 1}, pts) == Result::Error);
  assert(!dst[0] && pts == -1);
  frame.generation = out.Reset(2, 2);
  frame.uv.bytes = std::span(src).first(1);
  assert(out.Copy(frame, {dst, 2}, {uv, 2}, pts) == Result::Error);
  assert(!dst[0] && pts == -1);
  frame.uv.bytes = src;
  frame.generation = out.Reset(2, 2);
  for (int64_t timestamp : {12, 8, 8, 20})
  {
    frame.pts = timestamp;
    assert(out.Copy(frame, {dst, 2}, {uv, 2}, pts) == Result::Picture);
    assert(pts == timestamp);
  }
  frame.y.stride = SIZE_MAX;
  assert(out.Copy(frame, {dst, 2}, {uv, 2}, pts) == Result::Error);
  out.Reset(3, 2);
  assert(out.Next() == Result::Error);
}
