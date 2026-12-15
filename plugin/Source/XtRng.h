#pragma once
// The harnesses' seeded draws (out of XtToneCases.h in v609, as xt_tone's cases had it since v193, for xt_files'
// project edits too): a linear congruential generator, 16 bits a draw, the same on every machine for a seed.
#include <cstdint>

struct Rng {
    uint32_t s;
    uint32_t next() { s = s * 1103515245u + 12345u; return (s >> 8) & 0xffff; }
    int range(int lo, int hi) { return lo + (int)(next() % (uint32_t)(hi - lo + 1)); }
    bool one(int n) { return next() % (uint32_t)n == 0; }
};
