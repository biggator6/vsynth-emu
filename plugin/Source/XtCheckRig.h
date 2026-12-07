// What the rigs of the rom.2 ports' checks share (xt_osc's XtOscCheck.h, where these stood until v675, and xt_cosm's
// XtCosmCheck.h): a float read from the interpreter's memory and one written to it, whether two floats are the same
// bits, and the checks' random numbers, under the names their cases' lines call them by as members of a check.
#pragma once
#include "Sh4Interp.h"
#include "XtCheckCalls.h"
#include <bit>
#include <cstdint>

// A float read from the interpreter's memory, and one written to it
struct XtCheckFloatAt {
    Sh4& c;
    float operator()(uint32_t at) const { return xtCheckFloat(c, at); }
};
struct XtCheckFloatTo {
    Sh4& c;
    void operator()(uint32_t at, float x) const { c.wr32(at, std::bit_cast<uint32_t>(x)); }
};
// Whether two floats are the same bits
struct XtCheckSameBits {
    bool operator()(float a, float b) const { return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b); }
};
// The check's random numbers, 16 bits each
struct XtCheckRandom {
    uint32_t& seed;
    uint32_t operator()() const {
        seed = seed * 1103515245u + 12345u;
        return (seed >> 8) & 0xffff;
    }
};
// A random float from lo to hi, of the next of those numbers
struct XtCheckRandomFloat {
    XtCheckRandom& rnd;
    float operator()(float lo, float hi) const { return lo + (hi - lo) * (float)rnd() / 65535.0f; }
};
