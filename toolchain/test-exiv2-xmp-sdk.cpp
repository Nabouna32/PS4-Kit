/* SPDX-License-Identifier: MIT */
#include <string>
#include <limits>
#include <cstdio>
#define TXMP_STRING_TYPE std::string
#include "XMPSDK.hpp"

int main()
{
    if(!SXMPMeta::Initialize()) return 1;
    const long long values[]={0,4294967297LL,-4294967297LL,
        std::numeric_limits<long long>::max(),std::numeric_limits<long long>::min()};
    for(long long v:values){
        std::string text;
        SXMPUtils::ConvertFromInt64(v,"",&text);
        if(text!=std::to_string(v) || SXMPUtils::ConvertToInt64(text)!=v) return 2;
    }
    if(SXMPUtils::ConvertToInt64("0x100000001")!=4294967297LL) return 3;
    SXMPMeta::Terminate();
    std::puts("XMP SDK : conversions décimales signées 64 bits et hexadécimale exactes");
}
