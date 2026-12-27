// The SAMPLING page's settings, the chosen template's values (PluginSampling.h; out of PluginSampling.cpp in v725)
#include "PluginSampling.h"
#include <cmath>

namespace {
// The settings in Setting's order: each its ID in a template ([FW 0x897a167c]; XtFwTemplates.h), its range, and what a
// double-click puts it back to, which it is too before there is a template
struct SettingDef {
    int id;
    PluginSampling::Range range;
};
constexpr std::array<SettingDef, PluginSampling::kSettings> kSettingDefs { {
    { 0x4f8, { 0, 3, 0 } },
    { 0x4fd, { -12, 36, 0 } },
    { 0x4f9, { 0, 1, 0 } },
    { 0x4fa, { 0, 3, 0 } },
    { 0x4fb, { 0, 127, 64 } },        // [MAN] -12 dB, the first template's (p. 104)
    { 0x4fc, { 0, 100, 0 } },         // [MAN] 0 to 1000 ms (p. 110)
    // [MAN] p. 104: the values of the templates Comp and Limiter, as the others' leave each doing nothing
    { 0x4fe, { 0, 3, 0 } },
    { 0x4ff, { 0, 127, 64 } },
    { 0x500, { 0, 127, 12 } },
    { 0x501, { -50, 50, 0 } },
    { 0x502, { 0, 24, 0 } },
    { 0x503, { 0, 3, 2 } },
    { 0x504, { -60, 0, -36 } },
    { 0x505, { 0, 127, 80 } },
    { 0x506, { -50, 50, 0 } },
    { 0x507, { 0, 24, 0 } },
    { 0x508, { -60, 0, -60 } },
    { 0x509, { 0, 127, 0 } },
    { 0x50a, { 0, 2, 0 } },           // OFF, the plugin's own (d-44): the XT's templates have REC
    { 0x50b, { 0, 127, 100 } },
    { 0x50c, { 0, 2, 1 } },           // [MAN] 1MES, the first template's (p. 104)
    { 0x50e, { 1, 31, 4 } },          // [MAN] p. 111
    { 0x50f, { 0, 4, 1 } },
} };
// [FW 0x894a7404] Input Source as a template has it: ANALOG, OPTICAL, COAXIAL and (USB's its own flag) RESAMPL
constexpr int kAnalogSource = 0, kResampleSource = 3;

float timesOf(int dB) {
    return std::pow(10.0f, static_cast<float>(dB) / 20.0f);
}
}

const PluginSampling::Range& PluginSampling::range(Setting s) {
    return kSettingDefs[s].range;
}

XtTemplate PluginSampling::firstTemplate() {
    XtTemplate t;
    for (const SettingDef& def : kSettingDefs) t.at(def.id) = def.range.first;
    t.at(kSettingDefs[kSource].id) = kResampleSource;
    return t;
}

// The chosen template's; an input the plugin hasn't is its one, INPUT, and stays itself in the template
int PluginSampling::get(Setting s) const {
    const SettingDef& def = kSettingDefs[s];
    const int held = templates_.at(def.id);
    if (s == kSource) return held == kResampleSource ? kResample : kInput;
    return juce::jlimit(def.range.least, def.range.most, held);
}

void PluginSampling::set(Setting s, int value) {
    readTemplates();
    const SettingDef& def = kSettingDefs[s];
    const int to = juce::jlimit(def.range.least, def.range.most, value);
    if (to == get(s) || started()) return;
    const int held = to == kResample ? kResampleSource : kAnalogSource;
    templates_.set(def.id, s == kSource ? held : to);
    if (s == kPreGain) sampler_.setGain(timesOf(to));
    if (s == kPreGain || (s >= kPreEffect && s < kMetronome)) {
        if (wanted().on) want(true);
        return;
    }
    if (s == kClickLevel) {
        sampler_.setClickLevel(to);
        return;
    }
    setUpAgain();
}

// All of them another's: a template chosen, or put in
void PluginSampling::setAll() {
    sampler_.setGain(timesOf(get(kPreGain)));
    sampler_.setClickLevel(get(kClickLevel));
    setUpAgain();
}

void PluginSampling::setUpAgain() {
    const Phase now = phase();
    if (now == Phase::arming || now == Phase::ready) arm();   // as the XT's screen runs it
}
