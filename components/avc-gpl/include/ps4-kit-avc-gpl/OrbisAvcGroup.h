// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "OrbisAnnexB.h"
#include "OrbisAvcDecoder.h"
#include <ps4-kit/avc_session.hpp>

// Un groupe fermé progressif par instance. Le lecteur valide le SPS en amont.
// Le premier paquet du groupe suivant reste chez le lecteur pendant Drain.
class OrbisAvcGroup
{
public:
  using Decoder = OrbisAvcDecoder;
  using Result = Decoder::Result;
  using Plane = Decoder::Plane;
  using Session = ps4kit::AvcSession;

  [[nodiscard]] bool Open(int width, int height, size_t budget)
  {
    if (!budget || m_decoder || !m_session.open(width, height, budget))
      return false;
    Decoder::Buffer pool{m_session.surfaces(), 4 * m_session.spacing()};
    memset(pool.data(), 0, pool.size());
    if (!Session::sync(pool.data(), pool.size()))
      return false;
    m_decoder.emplace(m_session.handle(), pool, m_session.spacing(), m_session.capacity(),
                      width, height, (height + 15) & ~15,
                      [](Decoder::Buffer b) { return Session::sync(b.data(), b.size()); });
    return true;
  }

  [[nodiscard]] Result Submit(std::span<const uint8_t> packet, uint64_t pts, uint64_t dts,
                              Plane y, Plane uv, int64_t& outputPts)
  {
    if (!m_decoder || m_failed || m_draining)
      return Result::Error;
    const auto nal = OrbisAnnexB::Inspect(packet.data(), packet.size());
    const auto action = nal.Classify(m_submitted != 0);
    if (action != OrbisAnnexB::Boundary::Start && action != OrbisAnnexB::Boundary::Continue)
      return Fail();
    Ps4KitVd2Input unit{};
    if (!m_session.stage(packet.data(), packet.size(), pts, dts, 0, unit))
      return Fail();
    ++m_submitted;
    return Step(&unit, y, uv, outputPts);
  }

  [[nodiscard]] Result Drain(Plane y, Plane uv, int64_t& outputPts)
  {
    if (!m_decoder || m_failed || !m_submitted)
      return Result::Error;
    m_draining = true;
    return Step(nullptr, y, uv, outputPts);
  }

  [[nodiscard]] bool Close()
  {
    m_decoder.reset();
    return m_session.close();
  }

private:
  Result Fail()
  {
    m_failed = true;
    return Result::Error;
  }

  Result Step(Ps4KitVd2Input* unit, Plane y, Plane uv, int64_t& pts)
  {
    int64_t stamp{};
    const auto rc = m_decoder->Step(unit, y, uv, stamp);
    if (rc == Result::Picture)
    {
      if (++m_received > m_submitted)
        return Fail();
      pts = stamp;
    }
    else if (rc == Result::Error || (rc == Result::End && m_received != m_submitted))
      return Fail();
    return rc;
  }

  Session m_session;
  std::optional<Decoder> m_decoder;
  size_t m_submitted{}, m_received{};
  bool m_draining{}, m_failed{};
};
