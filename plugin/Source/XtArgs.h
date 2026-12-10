#pragma once
// A harness's or research tool's arguments as numbers: one reader for the checks (XT_*_MAIN) and research/tools, which
// build with -Iplugin/Source.  Moved from research/tools/vc2run.cpp (v204), so fxmap and xt_fx read theirs the same way.
#include "XtSwitches.h"
#include <charconv>
#include <cstdio>
#include <cstring>
#include <optional>

// The whole of s as a number, or none when it doesn't read as one
inline std::optional<int> intArg(const char* s) {
    int v = 0;
    const char* end = s + std::strlen(s);
    const auto [at, why] = std::from_chars(s, end, v);
    if (why != std::errc() || at != end) return std::nullopt;
    return v;
}

// A harness's `<rom> [cases] [seed]` (xt_midi's, v462; xt_preview's, v696): the rom, the cases and the seed, each number
// its default where it isn't given or doesn't read as one, and whether its switches to say the first difference and to
// stop there are set; none, after saying how it's called, without a rom
struct XtHarnessArgs {
    const char* rom = nullptr;
    long cases = 0;
    unsigned seed = 2024;
    bool first = false, stop = false;
};
inline std::optional<XtHarnessArgs> xtHarnessArgs(int argc, char** argv, const char* name, int cases,
                                                 const char* firstSwitch, const char* stopSwitch) {
    if (argc < 2) {
        std::fprintf(stderr, "%s <rom.2> [cases] [seed]\n", name);
        return std::nullopt;
    }
    XtHarnessArgs a;
    a.rom = argv[1];
    a.cases = argc > 2 ? intArg(argv[2]).value_or(cases) : cases;
    a.seed = argc > 3 ? (unsigned)intArg(argv[3]).value_or((int)a.seed) : a.seed;
    a.first = xtSwitch(firstSwitch) != nullptr;
    a.stop = xtSwitch(stopSwitch) != nullptr;
    return a;
}
