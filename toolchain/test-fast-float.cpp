/* SPDX-License-Identifier: MIT */
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <system_error>
#include <fast_float/fast_float.h>

template <typename Number, typename Char, std::size_t N>
static void exact(const Char (&text)[N], Number expected)
{
    Number value{};
    auto result = fast_float::from_chars(text, text + N - 1, value);
    assert(result.ec == std::errc{} && result.ptr == text + N - 1);
    assert(value == expected);
}

int main()
{
    exact("0.1", 0x1.999999999999ap-4);
    exact("0.1", 0x1.99999ap-4f);
    exact("9007199254740993", 9007199254740992.0);
    exact("1.7976931348623157e308", std::numeric_limits<double>::max());
    exact("4.9406564584124654e-324", std::numeric_limits<double>::denorm_min());
    exact("-42", -42);
    exact("18446744073709551615", std::numeric_limits<std::uint64_t>::max());
    exact(u"1.25", 1.25);
    const char negzero[] = "-0";
    double value = 1;
    auto r = fast_float::from_chars(negzero, negzero+2, value);
    assert(r.ec == std::errc{} && value == 0 && std::signbit(value));
    const char invalid[] = "abc";
    value = 17;
    r = fast_float::from_chars(invalid, invalid+3, value);
    assert(r.ec == std::errc::invalid_argument && r.ptr == invalid && value == 17);
    const char overflow[] = "1e9999";
    r = fast_float::from_chars(overflow, overflow+6, value);
    assert(r.ec == std::errc::result_out_of_range && r.ptr == overflow+6);
    const char partial[] = "12,5";
    r = fast_float::from_chars(partial, partial+4, value);
    assert(r.ec == std::errc{} && r.ptr == partial+2 && value == 12);
    const char int_overflow[] = "2147483648";
    std::int32_t integer = 23;
    r = fast_float::from_chars(int_overflow, int_overflow+10, integer);
    assert(r.ec == std::errc::result_out_of_range && integer == 23);
    const char hex[] = "1.8p1";
    r = fast_float::from_chars(hex, hex+5, value, fast_float::chars_format::hex);
    assert(r.ec == std::errc{} && r.ptr == hex+5 && value == 3);
}
