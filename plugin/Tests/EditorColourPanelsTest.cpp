// VSynthEmuEditorTest's checks of the rack panels drawn in their blocks' colours (EditorTest.h; v658, here from
// EditorColourTest.cpp and the VC-2's added in v661), each mode's after the checks both share (EditorColourTest.h): the
// V-Synth's OSC panel on ANALOG and on PCM with a wave, its COSM panel on a curve; the VC-2's OSC panel on VOCODER, its
// saw's band in the OSC's colour, and (v704) on PCM, its library's wave.  Each on the kind's first block whose colour
// isn't the accent, so the accent left shows
#include "EditorColourTest.h"
#include "TestControls.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiBlockColours.h"
#include "../Source/UiRack.h"
#include "../Source/UiVc2Kinds.h"
#include "../Source/UiVc2SynthPage.h"
#include "../Source/Vc2WavesInUse.h"
#include <utility>

namespace {

using BlockColour::drawnBlockOf;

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
// v704: the PCM face, its Wave Number at the library's first wave, a LITE one, and how long the waves' load may take
constexpr const char* kVc2Wave = "2fe";
constexpr float kVc2Pcm = 1.0f, kFirstWave = 1.0f;
constexpr double kWavesLoadMost = 60;   // seconds: the disk image's load takes about 2 (RomWavesTest.cpp)
constexpr float kLibraryWaves = 58.0f;  // [COR] the library's waves (wlflib.py; RomWavesShownTest finds 58 link files)

// A rack panel drawn: its block, the parameters set for it, what it shows then ("on ANALOG", for the message) and what
// is done once they're set, before its refresh (a wave loaded)
struct Drawn {
    int block;
    Settings settings;
    juce::String showing;
    std::function<void()> first {};
};

// The panel drawn, its block selected: in its block's colour, none of the accent; its pixels in that colour (v704)
int panelDrawn(SynthEditor& ed, VSynthEmuProcessor& p, const Drawn& d, TestChecks& check) {
    const Blocks::Block& b = Blocks::kPath[(size_t)d.block];
    auto& panel = dynamic_cast<FacedPanel&>(*BlockColour::holdersOf(ed, d.block).front());
    ed.select(d.block);
    int own = 0;
    withParams(p, d.settings, [&] {
        if (d.first) d.first();
        panel.refresh();
        BlockColour::drawnOwn(panel, *Blocks::colourOf(b), Blocks::blockName(b) + "'s panel " + d.showing, check);
        own = BlockColour::ownPixels(panel, *Blocks::colourOf(b));
    });
    panel.refresh();
    return own;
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
    skinChecks(p, check);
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
    // v704: on PCM, the library's wave drawn in the OSC's colour once the start has loaded the waves
    check(vc2WavesWait(kWavesLoadMost) && vc2Waves() != nullptr,
          "the VC-2's waves should load for its PCM display: " + vc2WavesStatus());
    const auto pcmAt = [&](float wave) {
        return Settings { { row(kVc2Switch), 1.0f },
                          { row(kVc2Type), kVc2Pcm },
                          { row(kVc2Wave), wave } };
    };
    const int withWave = panelDrawn(vc2, p, { *osc, pcmAt(kFirstWave), "on PCM (the library's wave)" }, check);
    // and the picture is the wave's: more of the OSC's colour than at the Wave Number's top, past the library's waves
    const float top = p.apvts.getParameterRange(row(kVc2Wave)).end;
    const int noWave = panelDrawn(vc2, p, { *osc, pcmAt(top), "on PCM at a number with no wave" }, check);
    check(top > kLibraryWaves && withWave > noWave,
          "the VC-2's PCM display should draw its wave's picture: " + std::to_string(withWave) + " pixels in the OSC's "
              + "colour at Wave 1, " + std::to_string(noWave) + " at Wave " + std::to_string((int)top));
    vc2.select(Blocks::kFirstSelected);
    skinChecks(p, check);
}
