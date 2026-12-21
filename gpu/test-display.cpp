// SPDX-License-Identifier: MIT
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef __ORBIS__
#include <orbis/VideoOut.h>
#include <cstddef>
static_assert(sizeof(OrbisVideoOutResolutionStatus) == 48);
static_assert(offsetof(OrbisVideoOutResolutionStatus, refreshRate) == 16);
int32_t (*volatile resolution)(int32_t, OrbisVideoOutResolutionStatus *) = sceVideoOutGetResolutionStatus;
#endif

#define VERIFY(x) do { if (!(x)) { std::fprintf(stderr, "Échec ligne %d : %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace {
enum class Transfer { unknown, sdr, pq };
enum class Gamut { bt709, bt2020 };
struct Mode {
    unsigned width, height, bits;
    Transfer transfer;
    Gamut gamut;
};
struct Display {
    bool pro, hdr10, uhd;
    Mode confirmed;
};
enum class Decision { ready, unsupported, unverified, pending, mismatch };

// Modèle de qualification uniquement. Le présentateur actuel est fixe.
Decision evaluate(const Display &d, Mode request, Mode observed)
{
    if (request.transfer == Transfer::unknown) return Decision::unverified;
    if (request.transfer == Transfer::pq && !d.hdr10) return Decision::unsupported;
    if (request.width == 3840 && (!d.pro || !d.uhd)) return Decision::unsupported;
    if (request.width != 1920 || request.height != 1080 || request.bits != 8 ||
        request.transfer != Transfer::sdr || request.gamut != Gamut::bt709)
        return Decision::unsupported;
    if (observed.transfer == Transfer::unknown) return Decision::pending;
    if (request.width != observed.width || request.height != observed.height ||
        request.bits != observed.bits || request.gamut != observed.gamut ||
        request.transfer != observed.transfer) return Decision::mismatch;
    return Decision::ready;
}

// Mire neutre, code SDR déjà encodé. Le résultat est une intensité de code,
// sans transformation électro-optique ni conversion HDR implicite.
unsigned map_code(unsigned code, unsigned bits, bool limited)
{
    VERIFY(bits == 8 || bits == 10);
    unsigned scale = 1u << (bits - 8);
    unsigned low = limited ? 16 * scale : 0;
    unsigned high = limited ? 235 * scale : (1u << bits) - 1;
    if (code <= low) return 0;
    if (code >= high) return 255;
    return ((code - low) * 255 + (high - low) / 2) / (high - low);
}

void ramps(unsigned bits, bool limited)
{
    unsigned last = 0, levels = 1;
    for (unsigned i = 0; i < (1u << bits); ++i) {
        unsigned value = map_code(i, bits, limited);
        VERIFY(value >= last && value <= 255);
        levels += value != last;
        last = value;
    }
    VERIFY(last == 255 && levels == (limited && bits == 8 ? 220u : 256u));
    std::printf("SDR %u bits %s : %u niveaux RGBA8\n", bits, limited ? "limitée" : "pleine", levels);
}

// Barres RVB, matrices de luminance non constante, plage limitée.
unsigned luma(Gamut gamut, unsigned rgb, unsigned bits)
{
    const unsigned r = gamut == Gamut::bt709 ? 2126 : 2627;
    const unsigned b = gamut == Gamut::bt709 ? 722 : 593;
    const unsigned g = 10000 - r - b;
    const unsigned y = ((rgb & 4) ? r : 0) + ((rgb & 2) ? g : 0) + ((rgb & 1) ? b : 0);
    const unsigned scale = 1u << (bits - 8);
    return 16 * scale + (219 * scale * y + 5000) / 10000;
}

void bars()
{
    // Noir, bleu, vert, cyan, rouge, magenta, jaune, blanc.
    const unsigned codes709[] = {16,32,173,188,63,78,219,235};
    const unsigned codes2020[] = {16,29,164,177,74,87,222,235};
    for (unsigned rgb = 0; rgb < 8; ++rgb) {
        VERIFY(luma(Gamut::bt709, rgb, 8) == codes709[rgb]);
        VERIFY(luma(Gamut::bt2020, rgb, 8) == codes2020[rgb]);
    }
    VERIFY(luma(Gamut::bt709, 4, 10) == 250);
    VERIFY(luma(Gamut::bt2020, 4, 10) == 294);
}

void cadence(unsigned fps, unsigned short_count, unsigned long_count)
{
    // Écran idéal à 60 Hz. Chaque index est un repère de la mire mobile.
    unsigned a = 0, b = 0;
    for (unsigned frame = 0; frame < fps; ++frame) {
        unsigned ticks = (frame + 1) * 60 / fps - frame * 60 / fps;
        VERIFY(ticks == 60 / fps || ticks == 60 / fps + 1);
        if (ticks == 60 / fps) ++a;
        else ++b;
    }
    VERIFY(a == short_count && b == long_count);
}
}

int main()
{
    bars();
    ramps(8, false);
    ramps(8, true);
    ramps(10, false);
    ramps(10, true);
    VERIFY(map_code(64, 10, true) == 0 && map_code(940, 10, true) == 255);
    VERIFY(map_code(64, 10, false) == 16 && map_code(940, 10, false) == 234);
    VERIFY(map_code(502, 10, true) == 128);
    cadence(24, 12, 12);
    cadence(25, 15, 10);
    cadence(30, 30, 0);
    cadence(50, 40, 10);
    cadence(60, 60, 0);
    const Mode sdr{1920,1080,8,Transfer::sdr,Gamut::bt709};
    const Mode deep{1920,1080,10,Transfer::sdr,Gamut::bt709};
    const Mode hdr{1920,1080,10,Transfer::pq,Gamut::bt2020};
    const Mode uhd{3840,2160,8,Transfer::sdr,Gamut::bt709};
    const Mode unknown{0,0,0,Transfer::unknown,Gamut::bt709};
    Display standard{false,false,false,sdr}, pro{true,true,true,hdr};
    VERIFY(evaluate(standard, hdr, sdr) == Decision::unsupported);
    VERIFY(evaluate(standard, uhd, sdr) == Decision::unsupported);
    VERIFY(evaluate(pro, hdr, hdr) == Decision::unsupported);
    VERIFY(evaluate(pro, uhd, uhd) == Decision::unsupported);
    VERIFY(evaluate(pro, deep, deep) == Decision::unsupported);
    VERIFY(evaluate(pro, unknown, unknown) == Decision::unverified);
    VERIFY(evaluate(pro, sdr, pro.confirmed) == Decision::mismatch);
    VERIFY(evaluate(pro, sdr, unknown) == Decision::pending);
    VERIFY(evaluate(pro, sdr, sdr) == Decision::ready);
    std::puts("PASS cadences synthétiques, refus et retour SDR simulé");
    return 0;
}
