#pragma once
#include <cstddef>
#include <cstdint>

// Inspect NAL framing only. A payload byte does not validate SPS/PPS data.
struct OrbisAnnexB
{
  bool annex{};
  bool sps{};
  bool pps{};
  bool idr{};
  bool nonIdrSlice{};
  bool unsupported{};

  // Une unité complète fournie par le démultiplexeur. Ne valide pas le SPS.
  enum class Boundary { Reject, Start, Continue, Rotate };
  Boundary Classify(bool active) const
  {
    if (!annex || unsupported)
      return Boundary::Reject;
    if (idr && sps && pps)
      return active ? Boundary::Rotate : Boundary::Start;
    if (active && nonIdrSlice && !sps && !pps)
      return Boundary::Continue;
    return Boundary::Reject;
  }

  static OrbisAnnexB Inspect(const uint8_t* data, std::size_t size)
  {
    if (!data)
      return {};
    std::size_t pos = 0;
    while (pos < size && data[pos] == 0)
      ++pos;
    if (pos < 2 || pos == size || data[pos++] != 1)
      return {};

    OrbisAnnexB result{};
    while (pos < size)
    {
      const auto header = data[pos++];
      const unsigned type = header & 31;
      const bool needsReference = type == 5 || type == 7 || type == 8;
      if ((header & 0x80) || !type || (needsReference && !(header & 0x60)))
        return {};

      const std::size_t payload = pos;
      std::size_t zeros = 0;
      bool next = false;
      while (pos < size)
      {
        const auto byte = data[pos++];
        if (byte == 0)
          ++zeros;
        else if (byte == 1 && zeros >= 2)
        {
          next = true;
          break;
        }
        else
          zeros = 0;
      }
      // A delimiter and trailing padding belong to neither NAL payload.
      if (pos - zeros - (next ? 1 : 0) == payload)
        return {};

      result.annex = true;
      const bool previousSlice = result.idr || result.nonIdrSlice;
      if (type >= 1 && type <= 5)
      {
        // Le paquet entier est soumis : les partitions et types de slices
        // mélangés ne font pas partie du contrat Videodec2 sélectionné.
        if (type == 5)
          result.idr = true;
        else if (type == 1)
          result.nonIdrSlice = true;
        else
          result.unsupported = true;
        if (result.idr && result.nonIdrSlice)
          result.unsupported = true;
      }
      else
      {
        if (type != 6 && type != 7 && type != 8 && type != 9 && type != 12)
          result.unsupported = true;
        // SPS/PPS/AUD après le début d'une image : ne pas considérer un
        // paquet d'accès ambigu comme une image valide du groupe en cours.
        if (previousSlice && (type == 7 || type == 8 || type == 9))
          result.unsupported = true;
        if (type == 7)
          result.sps = true;
        if (type == 8)
          result.pps = true;
      }
      if (!next)
        return result;
    }
    return {}; // Final delimiter without a NAL header.
  }
};
