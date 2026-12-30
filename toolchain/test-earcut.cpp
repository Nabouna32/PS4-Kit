/* SPDX-License-Identifier: MIT */
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>
#include <mapbox/earcut.hpp>

using Point = std::array<double, 2>;
using Polygon = std::vector<std::vector<Point>>;

static double area(const Point& a, const Point& b, const Point& c)
{
    return std::abs((b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]))/2;
}

static void check(const Polygon& polygon, std::size_t triangles, double expected, bool hole)
{
    std::vector<Point> flattened;
    for (const auto& ring : polygon)
        flattened.insert(flattened.end(),ring.begin(),ring.end());
    auto indices=mapbox::earcut<std::uint32_t>(polygon);
    assert(indices.size()==3*triangles);
    double sum=0;
    for (std::size_t n=0;n<indices.size();n+=3) {
        assert(indices[n]<flattened.size() && indices[n+1]<flattened.size() && indices[n+2]<flattened.size());
        const auto& a=flattened[indices[n]];
        const auto& b=flattened[indices[n+1]];
        const auto& c=flattened[indices[n+2]];
        const double ar=area(a,b,c);
        assert(ar>0);
        sum+=ar;
        const double x=(a[0]+b[0]+c[0])/3, y=(a[1]+b[1]+c[1])/3;
        assert(x>=0 && x<=4 && y>=0 && y<=4);
        if(hole) assert(!(x>1 && x<3 && y>1 && y<3));
        else assert(x<=1 || y<=1);
    }
    assert(std::abs(sum-expected)<1e-10);
}

int main()
{
    check({{{0,0},{4,0},{4,4},{0,4}},{{1,1},{1,3},{3,3},{3,1}}},8,12,true);
    check({{{0,0},{4,0},{4,1},{1,1},{1,4},{0,4}}},4,7,false);
    assert(mapbox::earcut<std::uint32_t>(Polygon{}).empty());
}
