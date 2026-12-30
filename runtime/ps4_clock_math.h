// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <time.h>

namespace ps4clock {
constexpr uint64_t ns_per_second=1000000000ull;
struct Anchor {
    uint64_t tsc=0, ns=0, mult=0; // 32.32 fixed point, ns/tick
    bool ok=false;
};

inline Anchor make_anchor(uint64_t frequency,uint64_t tsc,const struct timespec& now)
{
    Anchor a;
    if (frequency<1000000 || now.tv_sec<0 || now.tv_nsec<0 ||
        static_cast<uint64_t>(now.tv_nsec)>=ns_per_second) return a;
    const uint64_t seconds=static_cast<uint64_t>(now.tv_sec);
    const uint64_t nanoseconds=static_cast<uint64_t>(now.tv_nsec);
    if (seconds>(UINT64_MAX-nanoseconds)/ns_per_second) return a;
    const uint64_t mult=(ns_per_second<<32)/frequency;
    if (!mult) return a;
    a.tsc=tsc; a.ns=seconds*ns_per_second+nanoseconds; a.mult=mult; a.ok=true;
    return a;
}

// False means ask the real clock, not a synthetic zero or stale value.
// In particular, never turn a backwards TSC or a wrapped conversion into
// a far-future deadline. This does not prove cross-core/suspend monotonicity.
inline bool sample(const Anchor& a,uint64_t tsc,struct timespec* out)
{
    if (!a.ok || !a.mult || !out || tsc<a.tsc) return false;
    const uint64_t ticks=tsc-a.tsc;
    const unsigned __int128 elapsed=(static_cast<unsigned __int128>(ticks)*a.mult)>>32;
    if (elapsed>UINT64_MAX-a.ns) return false;
    const uint64_t ns=a.ns+static_cast<uint64_t>(elapsed);
    const uint64_t seconds=ns/ns_per_second;
    struct timespec value{};
    value.tv_sec=static_cast<time_t>(seconds);
    if (static_cast<uint64_t>(value.tv_sec)!=seconds) return false;
    value.tv_nsec=static_cast<long>(ns%ns_per_second);
    *out=value;
    return true;
}
} // namespace ps4clock
