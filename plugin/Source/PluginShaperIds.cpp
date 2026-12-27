// The XT's patch parameters as the plugin's: see PluginShaperIds.h (v743).  The IDs are rom.2's [FW 0x8936fa50, the
// knobs' list, and 0x8936fcc4, the switches'].
#include "PluginShaperIds.h"
#include "PluginParamIds.h"
#include <algorithm>
#include <iterator>
#include <vector>

namespace {

struct ShaperId {
    int id;
    const char* name;
};
using ShaperIds = std::vector<ShaperId>;

// An OSC's, by OSC 1's IDs, and how far on the other OSC's are
struct OscIds {
    int gap;
    ShaperIds ids;
};
const std::vector<OscIds> kOscIds {
    { 0x34, { { 0x2a4, "oscSwitch" }, { 0x2a7, "oscPitch" }, { 0x2ab, "oscCoarse" }, { 0x2ac, "oscFine" },
              { 0x2ae, "oscLevel" },  { 0x2b1, "anaWave" },  { 0x2b3, "anaPw" },     { 0x2b7, "anaFat" },
              { 0x2c7, "oscTime" },   { 0x2cc, "oscFormant" }, { 0x2d4, "vari" },    { 0x2d5, "energy" } } },
    { 0x3, { { 0x30d, "anaDetune" }, { 0x30e, "anaSubOct" }, { 0x30f, "anaSubLevel" } } },
    { 0x8, { { 0x3be, "lfoWave" }, { 0x3c0, "lfoRate" } } },
};

// A COSM's, each COSM's by its line
const ShaperIds kCosmIds {
    { 0x3e7, "Switch" },       { 0x8d0, "OdType" },      { 0x8d1, "OdLevel" },      { 0x8d2, "OdDrive" },
    { 0x8d5, "OdTone" },       { 0x8d9, "WsType" },      { 0x8db, "WsDrive" },      { 0x8dd, "WsDriveLfo" },
    { 0x8de, "WsTone" },       { 0x8e0, "WsToneLfo" },   { 0x8e2, "AmpType" },      { 0x8ea, "SpkType" },
    { 0x8eb, "ResType" },      { 0x8ec, "ResSize" },     { 0x8f0, "ResBalance" },   { 0x8f3, "Sb1Hpf" },
    { 0x8f4, "Sb1Lpf" },       { 0x8f7, "Sb1Octave" },   { 0x8f8, "Sb1Detune" },    { 0x8fb, "Sb1DetuneEnv" },
    { 0x8fc, "Sb1Width" },     { 0x8fe, "Sb1WidthLfo" }, { 0x901, "Sb2Q" },         { 0x902, "Sb2Lpf" },
    { 0x904, "Sb2Octave" },    { 0x905, "Sb2Detune" },   { 0x909, "Sb2Width" },     { 0x90e, "CombOctave" },
    { 0x90f, "CombDetune" },   { 0x912, "CombTone" },    { 0x915, "DualType" },     { 0x916, "Dual1Freq" },
    { 0x918, "Dual1Q" },       { 0x91b, "Dual2Freq" },   { 0x91d, "Dual2Q" },       { 0x920, "Filter" },
    { 0x921, "Reso" },         { 0x922, "ResoLfo" },     { 0x924, "Cutoff" },       { 0x926, "CutoffLfo" },
    { 0x927, "CutoffEnv" },    { 0x928, "Filter" },      { 0x929, "Reso" },         { 0x92d, "Cutoff" },
    { 0x92f, "CutoffLfo" },    { 0x933, "CompSustain" }, { 0x934, "CompLevel" },    { 0x936, "LimRatio" },
    { 0x93a, "FsDepth" },      { 0x93e, "FsBalance" },   { 0x941, "LofiBit" },      { 0x942, "LofiRate" },
    { 0x943, "LofiFilter" },   { 0x945, "LofiFilterLfo" }, { 0x946, "LofiFilterEnv" }, { 0x94a, "TbCutoff" },
    { 0x94c, "TbLfo" },        { 0x94d, "TbEnv" },       { 0x94e, "TbQ" },          { 0x950, "TbHpf" },
    { 0x952, "TbHpfLfo" },     { 0x953, "TbHpfEnv" },
};

// The patch's own, each under its whole name
const ShaperIds kPatchIds {
    { 0x111, "patchFine" },      { 0x113, "monoPoly" },        { 0x114, "legatoSwitch" },   { 0x115, "portamento" },
    { 0x118, "portaTime" },      { 0x294, "modSwitch" },       { 0x298, "modRelease" },     { 0x29a, "tvaLevel" },
    { 0x29d, "tvaPan" },         { 0x397, "cosm2EnvAAttack" }, { 0x399, "cosm2EnvADecay" }, { 0x3b1, "ampAttack" },
    { 0x3b4, "ampSustain" },     { 0x3b6, "ampRelease" },      { 0x3d0, "cosmLfoRate" },    { 0x3d6, "cosm2LfoWave" },
    { 0x3d8, "cosm2LfoRate" },   { 0x42f, "arpHold" },         { 0x430, "arpMotif" },
};

const char* pluginNameFor(const ShaperIds& rows, int id) {
    const auto at = std::ranges::find(rows, id, &ShaperId::id);
    return at == rows.end() ? nullptr : at->name;
}

} // namespace

std::optional<int> shaperWaveOsc(int id) {
    const auto* at = std::ranges::find(kShaperWaveIds, id);
    if (at == std::end(kShaperWaveIds)) return std::nullopt;
    return static_cast<int>(at - std::begin(kShaperWaveIds));
}

std::optional<juce::String> shaperParameter(int id, std::optional<int> line) {
    if (line) {
        const char* name = pluginNameFor(kCosmIds, id);
        return name == nullptr ? std::nullopt : std::optional(Params::cosmId(*line, name));
    }
    if (const char* name = pluginNameFor(kPatchIds, id)) return juce::String(name);
    for (const OscIds& group : kOscIds)
        for (int osc = 0; osc < static_cast<int>(std::size(kShaperWaveIds)); ++osc)
            if (const char* name = pluginNameFor(group.ids, id - osc * group.gap)) return Params::oscId(osc, name);
    return std::nullopt;
}
