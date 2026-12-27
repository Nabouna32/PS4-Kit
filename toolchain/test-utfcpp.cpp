/* SPDX-License-Identifier: MIT */
#include <utf8.h>
#include <cstdio>
#include <string>
int main()
{
    const std::string source="caf\xC3\xA9 \xF0\x9F\x98\x80";
    const std::u16string utf16=u"caf\u00e9 \U0001f600";
    const std::u32string utf32=U"caf\u00e9 \U0001f600";
    if(!utf8::is_valid(source) || utf8::distance(source.begin(),source.end())!=6 ||
       utf8::utf8to16(source)!=utf16 || utf8::utf8to32(source)!=utf32 ||
       utf8::utf16to8(utf16)!=source || utf8::utf32to8(utf32)!=source) return 1;
    auto it=source.begin();
    if(utf8::next(it,source.end())!='c') return 2;
    utf8::advance(it,4,source.end());
    if(utf8::next(it,source.end())!=0x1f600 || it!=source.end()) return 3;
    std::printf("UtfCpp : UTF-8/16/32, 6 points de code, surrogate non-BMP, conversions exactes\n");
    return 0;
}
