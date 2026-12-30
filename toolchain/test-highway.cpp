// SPDX-License-Identifier: MIT
#include <hwy/highway.h>
#include <hwy/aligned_allocator.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#ifndef HWY_COMPILE_ONLY_STATIC
#error Static Highway package definitions were not propagated
#endif
static_assert(HWY_TARGETS == HWY_SSE4, "Orbis Jaguar profile must not dispatch to AVX2");
static_assert(HWY_STATIC_TARGET == HWY_SSE4, "Unexpected Highway static target");
namespace hn = hwy::HWY_NAMESPACE;

__attribute__((noinline)) void Blend(const std::uint8_t* a, const std::uint8_t* b,
                                     std::uint8_t* out, std::size_t count)
{
    const hn::ScalableTag<std::uint8_t> d;
    const auto lanes = hn::Lanes(d);
    std::size_t i = 0;
    for (; i + lanes <= count; i += lanes)
        hn::StoreU(hn::SaturatedAdd(hn::LoadU(d, a+i), hn::LoadU(d, b+i)), d, out+i);
    for (; i < count; ++i)
    {
        const unsigned sum = static_cast<unsigned>(a[i]) + b[i];
        out[i] = static_cast<std::uint8_t>(sum > 255 ? 255 : sum);
    }
}

int main(int argc, char**)
{
    constexpr std::size_t count = 71;
    auto a = hwy::AllocateAligned<std::uint8_t>(count+2);
    auto b = hwy::AllocateAligned<std::uint8_t>(count+2);
    auto out = hwy::AllocateAligned<std::uint8_t>(count+2);
    if (!a || !b || !out) return 1;
    for (std::size_t i = 0; i < count+2; ++i)
    {
        a[i] = static_cast<std::uint8_t>((i*11+argc)%256);
        b[i] = static_cast<std::uint8_t>((i*23+3)%256);
        out[i] = 0x5a;
    }
    Blend(a.get()+1, b.get()+1, out.get()+1, count);
    if (out[0]!=0x5a || out[count+1]!=0x5a) return 2;
    for (std::size_t i = 1; i <= count; ++i)
    {
        const unsigned sum = static_cast<unsigned>(a[i])+b[i];
        if (out[i] != (sum > 255 ? 255 : sum)) return 3;
    }
    if ((hwy::SupportedTargets() & HWY_SSE4) == 0) return 4;
    std::printf("PASS SIMD %s, %zu bytes, unaligned + saturated + tail\n",
                hwy::TargetName(HWY_STATIC_TARGET), count);
    return 0;
}
