#pragma once
// What a firmware harness's main shares (xt_midi's, v462, and xt_preview's, v696, made one here in v696): its arguments
// (XtArgs.h), its cases one after another, and its verdict.  A harness's tally has `cases`, `different` and `failed`;
// the line of what it compared is its own.  XT_*_MAIN only.
#include "XtArgs.h"
#include <cstdio>
#include <string>

// The image didn't load: said, and the exit code that says so
inline int xtHarnessNoImage(const char* name) {
    std::printf("%s: no image\n", name);
    return 1;
}

// Each case in turn, `oneCase(n)`, until the cases are done or a call failed; with the stop switch set, none after the
// first case that differs
template <class Tally, class OneCase>
void xtHarnessCases(const XtHarnessArgs& a, Tally& t, OneCase&& oneCase) {
    for (long n = 0; n < a.cases && !t.failed; ++n) {
        const long before = t.different;
        oneCase(n);
        ++t.cases;
        if (a.stop && t.different > before) break;
    }
}

// The last lines, which fcheck reads: why a call failed, if one did, and how many differ (-1 for a failed run); exit 1
// for either
template <class Tally>
int xtHarnessVerdict(const char* name, const Tally& t, const std::string& error) {
    if (t.failed) std::printf("%s: a call failed: %s\n", name, error.c_str());
    std::printf("%s: %ld different\n", name, t.failed ? -1 : t.different);
    return t.failed || t.different ? 1 : 0;
}
