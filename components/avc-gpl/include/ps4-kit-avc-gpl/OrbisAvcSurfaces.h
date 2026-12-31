// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "OrbisAvcOutput.h"
#include <optional>
#include <vector>

// Un gestionnaire par décodeur, sur le thread vidéo. Les indices correspondent
// aux surfaces du fournisseur. Un saut ne libère aucune surface en vol.
class OrbisAvcSurfaces
{
public:
  using Output = OrbisAvcOutput;
  struct Ticket
  {
    size_t index;
    uint64_t serial;
  };

  explicit OrbisAvcSurfaces(size_t count) : m_slots(count) {}
  OrbisAvcSurfaces(const OrbisAvcSurfaces&) = delete;
  OrbisAvcSurfaces& operator=(const OrbisAvcSurfaces&) = delete;

  [[nodiscard]] std::optional<Ticket> Reserve(uint64_t generation)
  {
    if (!generation)
      return std::nullopt;
    for (size_t n = 0; n < m_slots.size(); ++n)
    {
      const size_t i = m_next;
      m_next = (i + 1) % m_slots.size();
      auto& slot = m_slots[i];
      if (slot.state == State::Free && slot.serial != UINT64_MAX)
      {
        slot.state = State::Pending;
        slot.generation = generation;
        return Ticket{i, ++slot.serial};
      }
    }
    return std::nullopt;
  }

  // Appeler uniquement une fois la surface lisible. Le fournisseur confirme
  // sa restitution, même si la génération est périmée ou la copie impossible.
  template<class Release>
  [[nodiscard]] Output::Result Complete(Ticket ticket, Output& output, Output::Frame frame,
                                        Output::Plane<uint8_t> y, Output::Plane<uint8_t> uv,
                                        int64_t& pts, Release release)
  {
    if (!Pending(ticket))
      return Output::Result::Stale;
    auto& slot = m_slots[ticket.index];
    if (frame.generation != slot.generation)
      return Output::Result::Stale;
    slot.state = State::Returning;
    int64_t timestamp{};
    const auto result = output.Copy(frame, y, uv, timestamp);
    if (!release(ticket.index))
      return Output::Result::Error;
    slot.state = State::Free;
    if (result == Output::Result::Picture)
      pts = timestamp;
    return result;
  }

  // A10 conserve une offre non acceptée jusqu’à la destruction du décodeur.
  [[nodiscard]] bool Retire(Ticket ticket)
  {
    if (!Pending(ticket))
      return false;
    m_slots[ticket.index].state = State::Retired;
    return true;
  }

  // Uniquement si le fournisseur garantit que la surface est libérée.
  [[nodiscard]] bool CancelConfirmed(Ticket ticket)
  {
    if (!Pending(ticket))
      return false;
    m_slots[ticket.index].state = State::Free;
    return true;
  }

private:
  enum class State { Free, Pending, Returning, Retired };
  struct Slot
  {
    State state{State::Free};
    uint64_t serial{};
    uint64_t generation{};
  };

  bool Pending(Ticket ticket) const
  {
    return ticket.index < m_slots.size() && m_slots[ticket.index].state == State::Pending &&
           m_slots[ticket.index].serial == ticket.serial;
  }

  size_t m_next{};
  std::vector<Slot> m_slots;
};
