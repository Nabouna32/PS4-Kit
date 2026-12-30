// SPDX-License-Identifier: MIT
#include "ps4_clock_math.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace ps4clock;
    const struct timespec t{2,3};
    struct timespec out{77,88};
    Anchor a=make_anchor(1000000000ull,1000,t);
    assert(a.ok && a.ns==2000000003ull && a.mult==(1ull<<32));
    assert(sample(a,1100,&out) && out.tv_sec==2 && out.tv_nsec==103);
    assert(sample(a,1000,&out) && out.tv_sec==2 && out.tv_nsec==3);
    assert(!sample(a,999,&out) && out.tv_sec==2 && out.tv_nsec==3);
    assert(!sample(a,1000,nullptr));
    assert(!sample(Anchor{},1000,&out));
    assert(!make_anchor(999999,1000,t).ok);
    assert(!make_anchor(UINT64_MAX,1000,t).ok);
    assert(!make_anchor(1000000000,1000,{-1,0}).ok);
    assert(!make_anchor(1000000000,1000,{0,-1}).ok);
    assert(!make_anchor(1000000000,1000,{0,1000000000}).ok);
    assert(!make_anchor(1000000000,1000,{(time_t)(UINT64_MAX/ns_per_second+1),0}).ok);
    Anchor max=make_anchor(1000000000,0,{(time_t)(UINT64_MAX/ns_per_second),
                                                   (long)(UINT64_MAX%ns_per_second)});
    assert(max.ok && max.ns==UINT64_MAX);
    assert(!sample(max,1,&out) && out.tv_sec==2 && out.tv_nsec==3);
    Anchor slow=make_anchor(1000000,0,{0,0});
    assert(!sample(slow,UINT64_MAX,&out) && out.tv_sec==2 && out.tv_nsec==3);
    Anchor half=make_anchor(2000000000ull,0,{0,999999999});
    assert(sample(half,5,&out) && out.tv_sec==1 && out.tv_nsec==1);
    assert(sample(half,0,&out) && out.tv_sec==0 && out.tv_nsec==999999999);
    puts("PASS clock anchor and bounded TSC conversion");
}
