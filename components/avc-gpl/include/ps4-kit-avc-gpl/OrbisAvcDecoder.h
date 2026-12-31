// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "OrbisAvcSurfaces.h"
#include <ps4-kit/videodec2.h>
#include <array>
#include <bit>

// Un décodeur progressif par séquence, sans recadrage haut/gauche.
// Le propriétaire conserve le handle, les entrées et le pool aligné jusqu'à
// DeleteDecoder. Après Error ou saut, détruire la session avant de recommencer.
class OrbisAvcDecoder
{
public:
  using Output = OrbisAvcOutput;
  using Result = Output::Result;
  using Plane = Output::Plane<uint8_t>;
  using Buffer = std::span<uint8_t>;
  using Sync = bool (*)(Buffer);

  OrbisAvcDecoder(void* handle, Buffer pool, size_t spacing, size_t capacity,
                  uint32_t width, uint32_t height, uint32_t coded, Sync sync)
    : m_handle(handle), m_capacity(capacity), m_width(width), m_height(height),
      m_coded(coded), m_sync(sync)
  {
    if (!handle || !sync || !capacity || capacity > spacing || spacing > pool.size() / 4 ||
        coded < height || (coded & 1))
      return;
    for (size_t i = 0; i < m_slots.size(); ++i)
      m_slots[i].buffer = pool.subspan(i * spacing, spacing);
    m_generation = m_output.Reset(width, height);
    m_failed = m_output.Next() == Result::Error;
  }

  // Une entrée nulle démarre ou poursuit la vidange. Seul Picture publie les plans.
  [[nodiscard]] Result Step(Ps4KitVd2Input* input, Plane y, Plane uv, int64_t& pts)
  {
    if (m_failed)
      return Result::Error;
    if (!input && m_output.Next() == Result::End)
      return Result::End;
    if (input && (m_output.Next() != Result::NeedInput || input->size != sizeof(*input) ||
                  !input->data || !input->bytes))
      return Fail();
    if (!input)
      m_output.Drain();

    const auto ticket = m_surfaces.Reserve(m_generation);
    if (!ticket)
      return Fail();
    auto& offered = m_slots[ticket->index];
    Ps4KitVd2Frame frame{};
    frame.size = sizeof(frame);
    frame.base = offered.buffer.data();
    frame.bytes = m_capacity;
    Ps4KitVd2Picture picture{};
    picture.size = sizeof(picture);
    const int rc = input ? sceVideodec2Decode(m_handle, input, &frame, &picture)
                         : sceVideodec2Flush(m_handle, &frame, &picture);
    if (rc || picture.error || picture.size != sizeof(picture) || frame.accepted > 1 ||
        frame.base != offered.buffer.data())
      return Fail();
    if (frame.accepted)
      offered.pending = ticket;
    else if (!m_surfaces.Retire(*ticket))
      return Fail();

    if (!picture.valid)
      return input ? Result::NeedInput : m_output.Finish(m_generation);

    for (auto& slot : m_slots)
    {
      if (!slot.pending || slot.buffer.data() != picture.base)
        continue;
      if (!ps4_kit_vd2_valid_nv12(&picture, m_capacity, m_width, m_height, m_coded) ||
          !m_sync(slot.buffer))
        return Fail();
      const auto source = Output::FromNV12(slot.buffer.first(picture.bytes),
          picture.stride ? picture.stride : picture.pitch, m_coded, 0, m_generation);
      int64_t ignored{};
      Ps4KitVd2AvcInfo info{};
      info.size = sizeof(info);
      auto release = [&](size_t) {
        return m_sync(slot.buffer) && !sceVideodec2GetPictureInfo(&picture, &info, nullptr) &&
               info.size == sizeof(info) && info.valid == 1;
      };
      if (m_surfaces.Complete(*slot.pending, m_output, source, y, uv, ignored, release) !=
          Result::Picture)
        return Fail();
      slot.pending.reset();
      pts = std::bit_cast<int64_t>(info.pts);
      return Result::Picture;
    }
    return Fail();
  }

private:
  Result Fail()
  {
    m_failed = true;
    return Result::Error;
  }

  struct Slot
  {
    Buffer buffer;
    std::optional<OrbisAvcSurfaces::Ticket> pending;
  };
  void* m_handle;
  size_t m_capacity;
  uint32_t m_width, m_height, m_coded;
  Sync m_sync;
  std::array<Slot, 4> m_slots{};
  OrbisAvcSurfaces m_surfaces{m_slots.size()};
  Output m_output;
  uint64_t m_generation{};
  bool m_failed{true};
};
