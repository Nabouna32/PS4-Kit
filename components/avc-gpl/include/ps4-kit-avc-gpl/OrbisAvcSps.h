// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

// Sous-ensemble progressif 4:2:0 8 bits du fournisseur Orbis.
class OrbisAvcSps
{
public:
  static bool Supports(std::span<const uint8_t> data, int width, int height)
  {
    if (width <= 0 || width > 1920 || height <= 0 || height > 1080)
      return false;
    bool found = false;
    size_t zeros = 0;
    for (size_t i = 0; i + 1 < data.size(); ++i)
    {
      if (data[i] == 1 && zeros >= 2)
      {
        const auto type = data[i + 1] & 31;
        if (type == 5)
          return found;
        if (type == 7)
        {
          if (found || !OrbisAvcSps{}.Parse(data.subspan(i + 2), width, height))
            return false;
          found = true;
        }
      }
      zeros = data[i] == 0 ? zeros + 1 : 0;
    }
    return false;
  }

private:
  unsigned Read(unsigned n)
  {
    if (n > 31 || m_bit + n > m_size * 8)
    {
      m_error = true;
      return 0;
    }
    unsigned v = 0;
    while (n--)
    {
      v = (v << 1) | ((m_bytes[m_bit / 8] >> (7 - m_bit % 8)) & 1);
      ++m_bit;
    }
    return v;
  }

  unsigned UE()
  {
    unsigned n = 0;
    while (!m_error && !Read(1))
      if (++n > 16)
      {
        m_error = true;
        return 0;
      }
    return (1u << n) - 1 + Read(n);
  }

  bool Parse(std::span<const uint8_t> src, unsigned width, unsigned height)
  {
    unsigned zeros = 0;
    for (auto b : src)
    {
      if (zeros >= 2 && b == 1)
      {
        m_size -= zeros;
        break;
      }
      if (zeros == 2 && b == 3)
      {
        zeros = 0;
        continue;
      }
      if (m_size == m_bytes.size())
        return false;
      m_bytes[m_size++] = b;
      zeros = b ? 0 : zeros + 1;
    }
    const auto profile = Read(8);
    Read(8);
    if ((profile != 66 && profile != 77 && profile != 100) || Read(8) > 51 || UE() > 31)
      return false;
    if (profile == 100 && (UE() != 1 || UE() || UE() || Read(1) || Read(1)))
      return false;
    if (UE() > 12)
      return false;
    const auto poc = UE();
    if ((poc == 0 && UE() > 12) || (poc != 0 && poc != 2) || UE() > 4 || Read(1))
      return false;
    const auto w = (UE() + 1) * 16;
    const auto h = (UE() + 1) * 16;
    if (!Read(1))
      return false;
    Read(1);
    unsigned bottom = 0;
    if (Read(1))
    {
      if (UE() || UE() || UE())
        return false;
      bottom = 2 * UE();
    }
    Read(1); // vui_parameters_present_flag
    return !m_error && w == width && h == height + bottom && bottom < 16;
  }

  std::array<uint8_t, 512> m_bytes{};
  size_t m_size{}, m_bit{};
  bool m_error{};
};
