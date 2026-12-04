// VSynthEmuEditorTest's checks of the rack panels drawn in their blocks' colours (EditorTest.h; v658, here from
// EditorColourTest.cpp and the VC-2's added in v661), each mode's after the checks both share (EditorColourTest.h): the
// V-Synth's OSC panel on ANALOG and on PCM with a wave, its COSM panel on a curve; the VC-2's OSC panel on VOCODER, its
// saw's band in the OSC's colour.  Each on the kind's first block whose colour isn't the accent, so the accent left shows
#include "EditorColourTest.h"
#include "TestControls.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiBlockColours.h"
#include "../Source/UiRack.h"
#include "../Source/UiVc2Kinds.h"
#include "../Source/UiVc2SynthPage.h"
#include <utility>

namespace {

using BlockColour::drawnBlockOf;
using Settings = std::vector<std::pair<juce::String, float>>;

constexpr float kAnalogType = 0.0f;     // OSC Type's ANALOG (Params::kOscTypePcm is its PCM)
constexpr float kResponseType = 0.0f;   // COSM Type's first, whose display is its response's curve
// The VC-2's OSC rows (UiVc2Rack.cpp's oscModel and paintVc2Display): its switch and Type, the saw's LPF and level, the
// noise's share of the balance
constexpr const char* kVc2Switch = "2e4";
constexpr const char* kVc2Type = "2e5";
constexpr const char* kSawLpf = "354";
constexpr const char* kSawLevel = "355";
constexpr const char* kNoiseShare = "35f";
constexpr float kVc2Vocoder = 3.0f;   // [FW] OSC Type's VOCODER (UiVc2Rack.cpp's kVocoder)
constexpr float kRowTop = 127.0f;     // a row's top (UiVc2Rack.cpp's kMaxValue)

// Parameters set for a check and put back as they were found after it, the last set first
void withParams(VSynthEmuProcessor& p, const Settings& settings, const std::function<void()>& during) {
    Settings was;
    for (const auto& [id, value] : settings) {
        auto* param = p.apvts.getParameter(id);
        was.emplace_back(id, param != nullptr ? param->convertFrom0to1(param->getValue()) : 0.0f);
        setParam(p, id, value);
    }
    during();
    for (auto it = was.rbegin(); it != was.rend(); ++it) setParam(p, it->first, it->second);
}

// A rack panel drawn: its block, the parameters set for it, what it shows then ("on ANALOG", for the message) and what
// is done once they're set, before its refresh (a wave loaded)
struct Drawn {
    int block;
    Settings settings;
    juce::String showing;
    std::function<void()> first {};
};

// The panel drawn, its block selected: in its block's colour, none of the accent
void panelDrawn(SynthEditor& ed, VSynthEmuProcessor& p, const Drawn& d, TestChecks& check) {
    const Blocks::Block& b = Blocks::kPath[(size_t)d.block];
    auto& panel = dynamic_cast<FacedPanel&>(*BlockColour::holdersOf(ed, d.block).front());
    ed.select(d.block);
    withParams(p, d.settings, [&] {
        if (d.first) d.first();
        panel.refresh();
        BlockColour::drawnOwn(panel, *Blocks::colourOf(b), Blocks::blockName(b) + "'s panel " + d.showing, check);
    });
    panel.refresh();
}

}

void colourChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    BlockColour::blockChecks(ed, check);
    const auto osc = drawnBlockOf(Blocks::Kind::osc), cosm = drawnBlockOf(Blocks::Kind::cosm);
    check(osc && cosm, "no OSC or no COSM has a colour other than the accent");
    if (!osc || !cosm) return;
    const int oscIndex = Blocks::kPath[(size_t)*osc].index, cosmIndex = Blocks::kPath[(size_t)*cosm].index;
    const juce::String on = Params::oscId(oscIndex, Params::kOscSwitch);
    const juce::String type = Params::oscId(oscIndex, Params::kOscType);
    panelDrawn(ed, p, { *osc, { { on, 1.0f }, { type, kAnalogType } }, "on ANALOG" }, check);
    const auto load = [&] {
        p.loadFile(writeTestWave(work, 1), oscIndex);
    };
    panelDrawn(ed, p, { *osc, { { on, 1.0f }, { type, (float)Params::kOscTypePcm } }, "on PCM with a wave", load },
               check);
    const Settings curve { { Params::cosmId(cosmIndex, "Switch"), 1.0f },
                           { Params::cosmId(cosmIndex, "Type"), kResponseType } };
    panelDrawn(ed, p, { *cosm, curve, "on a curve" }, check);
    ed.select(Blocks::kFirstSelected);
}

void vc2ColourChecks(SynthEditor& vc2, VSynthEmuProcessor& p, TestChecks& check) {
    BlockColour::blockChecks(vc2, check);
    const auto osc = drawnBlockOf(Blocks::Kind::osc);
    if (!osc) return;   // said by blockChecks
    const int zone = vc2.vc2Synth().zone(), oscIndex = Blocks::kPath[(size_t)*osc].index;
    const auto row = [&](const char* name) {
        return Vc2Blocks::param(zone, Blocks::Kind::osc, oscIndex, name);
    };
    const Settings vocoder { { row(kVc2Switch), 1.0f },
                             { row(kVc2Type), kVc2Vocoder },
                             { row(kSawLpf), kRowTop },
                             { row(kSawLevel), kRowTop },
                             { row(kNoiseShare), 0.0f } };
    panelDrawn(vc2, p, { *osc, vocoder, "on VOCODER (the saw band)" }, check);
    vc2.select(Blocks::kFirstSelected);
}
