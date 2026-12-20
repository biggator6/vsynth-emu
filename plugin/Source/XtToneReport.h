#pragma once
// xt_tone's tally: what it compared and each kind of difference, the first few said with their case and block.  Moved
// from XtToneCheck.cpp (v714, split as the work reached it), its two switches read through XtSwitches.h, and `held`
// beside `bad`.
#include "XtSwitches.h"
#include "XtToneCases.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

struct XtToneReport {
    static constexpr long kSaid = 3;   // a kind's differences said, all others counted
    std::map<std::string, long> kinds;
    long checks = 0;
    XtTonePads pads {};   // v361: check-pad-cc's replays' state (XtToneCases.h)
    int caseNo = 0, firstCase = -1;
    bool first = xtSwitch("XT_TONE_FIRST") != nullptr;   // only each case's first difference
    bool stop = xtSwitch("XT_TONE_STOP") != nullptr;     // the run ends at its first difference

    void bad(const std::string& kind, const char* fmt, double a, double b, int blk) {
        if (stop) {
            std::printf("tone: 1 different, at case %d: %s\n", caseNo, kind.c_str());
            std::exit(0);
        }
        const long before = kinds[kind]++;
        const bool show = first ? firstCase != caseNo : before < kSaid;
        firstCase = caseNo;
        if (!show) return;
        std::printf("  case %d block %d %s: ", caseNo, blk, kind.c_str());
        std::printf(fmt, a, b);
        std::printf("\n");
    }

    // One comparison: the port's within `most` of what's wanted
    void held(const char* kind, double want, double port, double most, int blk) {
        ++checks;
        if (std::fabs(want - port) > most) bad(kind, "want %.6f port %.6f", want, port, blk);
    }
};
