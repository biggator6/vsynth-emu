#pragma once
// What xt_fx's checks of the frame's way through the unit share (XtFxCheckUnit.cpp, XtFxCheckUnitRef.cpp; v274): an
// image's way as the check knows it, and the image's own truncation of the bus.  XT_FX_MAIN only.
#ifdef XT_FX_MAIN
#include "XtFxCheck.h"
#include <functional>
#include <numbers>

namespace xtfxcheck {
// [FW] The frame's way through the unit as this check knows it, an image a row, written apart from XtFxImage.cpp so that
// a gain wrong there shows: the bus's truncation routine with the floats it takes and the words it leaves (rom.2's
// 0x894db2b0, rom.4's 0x89396200, one routine on each image's buffers), the frame's gain into the chip, the system EQ's
// Switch and Master Level, the level MAIN and MULTI come out at, and whether DIR comes out
struct UnitWay {
    const FxIds& fx;
    const char* whose;     // what the results' lines call the frame: "the" (rom.2's, as before v274) or "vc2's"
    uint32_t truncate, floats, words;
    float frameGain;
    int eqSwitch, masterLevel;
    double level;          // rom.2's ⅛, the plugin's tones at Out Gain 0; rom.4's frame whole, the chip's ×2
    // rom.2's DIR is in the output; the frame reaches none of rom.4's (VC2_VOCAL_DESIGNER.md, "Program A's routing"),
    // which the mic does and the output leaves out (v805)
    bool dirOut;
};
const UnitWay& rom2Way();
const UnitWay& vc2Way();

// The image's own truncation in an interpreter: a block of 32 frames of 8 floats in, their int32 words out
struct Truncation {
    Sh4 c;
    const UnitWay& way;
    Truncation(const char* rom, const UnitWay& w);
    bool run(const float* in, int32_t* out);
    static constexpr int kWords = 256;
};

// What the unit's driver was asked for, and the sampler's routing where given (v724), sent and played until the chip
// has it
inline void sendAsked(XtFxUnit& u, const std::optional<XtFxSampling>& sampler = {}) {
    XtFxControl& c = u.control();
    if (sampler) c.sample(sampler);
    c.update();
    u.settle();
}

// A unit on an image with these parameters set by ID, sent and played until the chip has them (v400: what the input's
// checks each start from)
inline std::unique_ptr<XtFxUnit> settledUnit(const char* rom, const XtFxImage& image,
                                             const std::vector<std::pair<int, int>>& sets) {
    auto u = std::make_unique<XtFxUnit>(rom, image);
    for (const auto& [id, value] : sets) u->control().set(id, value);
    sendAsked(*u);
    return u;
}

// A frame of the outside input (int32 L then R) through the unit, with the bus frame given beside it, or a silent one
// (v805, one for the checks that each did it)
inline std::array<float, 2> playInput(XtFxUnit& u, const int32_t* in, const float* frame = nullptr) {
    static constexpr float kSilent[8] = {};
    std::array<float, 2> lr {};
    u.pushInput(in, 1);
    u.process(frame ? frame : kSilent, lr.data(), 1);
    return lr;
}

// The outside input `in` (int32 L then R a frame) through the unit a frame at a time, a silent bus beside it: the words
// handed back for each frame, words 4 and 5
inline std::vector<int32_t> handedBack(XtFxUnit& u, const std::vector<int32_t>& in) {
    std::vector<int32_t> back(in.size());
    for (size_t i = 0; i + 1 < in.size(); i += 2) {
        playInput(u, &in[i]);
        back[i] = u.returned()[0];
        back[i + 1] = u.returned()[1];
    }
    return back;
}

void unitConversion(const char* rom, uint32_t seed, const UnitWay& way);   // XtFxCheckUnit.cpp
void unitLevels(const char* rom, bool print, const UnitWay& way);
// XtFxCheckUnitRef.cpp.  With `edits` (v724, v805), each event's change to the unit's driver and to the reference's is
// theirs, in the place of the image's own, the analog input's noise goes in on both, and `what` is what the line calls
// the frame
using BothEdits = std::function<void(XtFxControl& unit, XtFxControl& reference, Rng& r)>;
void unitAgainstReference(const char* rom, int randomEvents, uint32_t seed, const UnitWay& way,
                          const char* what = "frame", const BothEdits& edits = {});
void micPreEffect(const char* rom, int events, uint32_t seed);   // XtFxCheckVc2Mic.cpp, v805
// XtFxCheckPreEffect.cpp (v724): the sampler's pre-effects, their levels and against the reference
void preEffectsThroughUnit(const char* rom, int randomEvents, uint32_t seed);
} // namespace xtfxcheck
#endif
