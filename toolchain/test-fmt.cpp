/* SPDX-License-Identifier: MIT */
#include <fmt/format.h>
#include <fmt/compile.h>
#include <fmt/chrono.h>
#include <fmt/ranges.h>
#include <fmt/xchar.h>
#include <fmt/os.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <cstdio>
#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr, "Échec ligne %d\n", __LINE__); return 1; } } while (0)
int main(int argc,char** argv)
{
    REQUIRE(argc==2 && FMT_VERSION==120201);
    REQUIRE(fmt::format("{} {:+.2f} {:04x}", INT64_C(4294967297), 3.5, 42)=="4294967297 +3.50 002a");
    REQUIRE(fmt::format(FMT_COMPILE("{}-{}"), 12, 21)=="12-21");
    REQUIRE(fmt::format("{} {}", "caf\xC3\xA9", "\xF0\x9F\x8E\xB5")=="caf\xC3\xA9 \xF0\x9F\x8E\xB5");
    REQUIRE(fmt::format("{:%M:%S}", std::chrono::seconds(125))=="02:05");
    REQUIRE(fmt::format("{}",std::array<int,3>{1,2,3})=="[1, 2, 3]");
    auto wide=fmt::format(L"{}",fmt::wstring_view(L"ABC",3));
    REQUIRE(wide.size()==3 && wide[0]==L'A' && wide[1]==L'B' && wide[2]==L'C');
    // Le chemin est un fichier temporaire fourni explicitement par le témoin.
    static constexpr char data[]="PS4 Kit fmt original\n";
    {
        fmt::file file(argv[1],fmt::file::RDWR|fmt::file::CREATE|fmt::file::TRUNC|O_CLOEXEC|O_NONBLOCK);
        const int fdflags=fcntl(file.descriptor(),F_GETFD,0);
        const int statusflags=fcntl(file.descriptor(),F_GETFL,0);
        REQUIRE(fdflags>=0 && (fdflags&FD_CLOEXEC)!=0);
        REQUIRE(statusflags>=0 && (statusflags&O_NONBLOCK)!=0);
        REQUIRE(file.write(data,sizeof(data)-1)==sizeof(data)-1 && file.size()==sizeof(data)-1);
    }
    {
        fmt::file file(argv[1],fmt::file::RDONLY);
        char bytes[sizeof(data)]={};
        REQUIRE(file.read(bytes,sizeof(data)-1)==sizeof(data)-1);
        REQUIRE(!std::memcmp(bytes,data,sizeof(data)-1));
    }
    fmt::pipe p;
    REQUIRE(p.write_end.write(data,sizeof(data)-1)==sizeof(data)-1);
    char bytes[sizeof(data)]={};
    REQUIRE(p.read_end.read(bytes,sizeof(data)-1)==sizeof(data)-1 && !std::memcmp(bytes,data,sizeof(data)-1));
    std::puts("fmt : nombres, UTF-8, chrono, ranges, wchar, fichier explicite et pipe local");
    return 0;
}
