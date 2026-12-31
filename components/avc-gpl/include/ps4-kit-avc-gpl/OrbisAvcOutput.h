// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <cstring>
#include <span>

// Une instance par décodeur, pilotée par le thread vidéo. Les surfaces sont
// empruntées uniquement pendant Copy. Le propriétaire assure leur restitution.
class OrbisAvcOutput
{
public:
  enum class Result { NeedInput, Flush, Picture, End, Stale, Error };

  template<typename Byte>
  struct Plane
  {
    std::span<Byte> bytes;
    size_t stride;
  };

  struct Frame
  {
    Plane<const uint8_t> y, uv;
    int64_t pts;
    uint64_t generation;
  };

  // NV12 contigu à pas commun. Même en cas de géométrie invalide, transmettre
  // la trame à Complete pour restituer la surface sans publier de PTS.
  [[nodiscard]] static Frame FromNV12(std::span<const uint8_t> bytes, size_t stride,
                                      size_t storedHeight, int64_t pts, uint64_t generation)
  {
    if (!stride || !storedHeight || storedHeight % 2 || storedHeight > bytes.size() / stride)
      return {{}, {}, pts, generation};
    const size_t offset = stride * storedHeight;
    return {{bytes.first(offset), stride}, {bytes.subspan(offset), stride}, pts, generation};
  }

  uint64_t Reset(size_t width, size_t height)
  {
    m_width = width;
    m_height = height;
    m_state = width && height && !(width % 2) && !(height % 2)
                  ? Result::NeedInput : Result::Error;
    return ++m_generation;
  }

  Result Next() const { return m_state; }

  Result Drain()
  {
    if (m_state == Result::NeedInput)
      m_state = Result::Flush;
    return m_state;
  }

  // Seul le signal explicite du décodeur termine la vidange.
  Result Finish(uint64_t generation)
  {
    if (generation != m_generation)
      return Result::Stale;
    if (m_state == Result::Flush)
      m_state = Result::End;
    else if (m_state != Result::End)
      m_state = Result::Error;
    return m_state;
  }

  // Destination indépendante de la surface SDK. Conserver le PTS de sortie
  // dans sa base de temps, même lorsque les paquets arrivent dans un autre ordre.
  Result Copy(const Frame& frame, Plane<uint8_t> y, Plane<uint8_t> uv, int64_t& pts)
  {
    if (frame.generation != m_generation)
      return Result::Stale;
    if ((m_state != Result::NeedInput && m_state != Result::Flush) ||
        !Fits(frame.y, m_height) || !Fits(frame.uv, m_height / 2) ||
        !Fits(y, m_height) || !Fits(uv, m_height / 2))
      return m_state = Result::Error;
    const auto srcY = Extent(frame.y, m_height);
    const auto srcUV = Extent(frame.uv, m_height / 2);
    const auto dstY = Extent(y, m_height);
    const auto dstUV = Extent(uv, m_height / 2);
    if (Overlaps(dstY, dstUV) || Overlaps(dstY, srcY) || Overlaps(dstY, srcUV) ||
        Overlaps(dstUV, srcY) || Overlaps(dstUV, srcUV))
      return m_state = Result::Error;
    CopyRows(frame.y, y, m_height);
    CopyRows(frame.uv, uv, m_height / 2);
    pts = frame.pts;
    return Result::Picture;
  }

private:
  template<typename Byte>
  bool Fits(Plane<Byte> plane, size_t rows) const
  {
    return plane.stride >= m_width && plane.bytes.size() >= m_width &&
           rows - 1 <= (plane.bytes.size() - m_width) / plane.stride;
  }

  // Fits garantit le calcul sans débordement. Inclure les intervalles entre
  // lignes, mais pas la capacité inutilisée après la dernière ligne visible.
  template<typename Byte>
  std::span<const uint8_t> Extent(Plane<Byte> plane, size_t rows) const
  {
    return plane.bytes.first((rows - 1) * plane.stride + m_width);
  }

  static bool Overlaps(std::span<const uint8_t> a, std::span<const uint8_t> b)
  {
    const auto x = reinterpret_cast<std::uintptr_t>(a.data());
    const auto y = reinterpret_cast<std::uintptr_t>(b.data());
    return x <= y ? y - x < a.size() : x - y < b.size();
  }

  void CopyRows(Plane<const uint8_t> src, Plane<uint8_t> dst, size_t rows) const
  {
    for (size_t i = 0; i < rows; ++i)
      std::memcpy(dst.bytes.data() + i * dst.stride, src.bytes.data() + i * src.stride, m_width);
  }

  Result m_state{Result::Error};
  uint64_t m_generation{};
  size_t m_width{}, m_height{};
};
