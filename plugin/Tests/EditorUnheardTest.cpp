// VSynthEmuEditorTest's check of a block nothing of which is heard (EditorTest.h; v715, the user's "Dim it instead",
// 2026-12-20; research/UI_DESIGN_VC2.md, d-31): the VC-2's COSM 2, which rom.4's tone never renders
// (`Vc2Tone::renderWhole`), drawn faint in each zone wherever the block is drawn: its chip on the path, its rack panel,
// its views in the lower panel and its tiles in ENVELOPES and LFOs, the lower panel's line saying why while it is
// selected.  Every other block, and every one of the V-Synth's, drawn whole.
#include "EditorTest.h"
#include "TestControls.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/UiCosmPanel.h"
#include "../Source/UiLowerPanel.h"
#include "../Source/UiOscPanel.h"
#include "../Source/UiPath.h"
#include "../Source/UiVc2Kinds.h"
#include "../Source/UiVc2SynthPage.h"

namespace {

using Blocks::Kind;
constexpr int kCurrentZone = 0x140;   // [FW] ZONE1, ZONE2
constexpr int kUnheardCosm = 1;       // [FW] COSM 2: rom.4's tone renders COSM 1 alone
constexpr int kStripeX = 1;           // a column of a chip's stripe at its left (UiPath.cpp's 3 pixels)
constexpr uint8_t kOpaque = 255;

bool faintIn(const SynthEditor& ed, const Blocks::Block& b) {
    return ed.vc2() && b.kind == Kind::cosm && b.index == kUnheardCosm;
}

// Drawn faint: its own alpha, or one above it, under 1
bool faint(const juce::Component* c) {
    float alpha = 1.0f;
    for (; c != nullptr; c = c->getParentComponent()) alpha *= c->getAlpha();
    return alpha < 1.0f;
}

void drawnAs(bool want, bool is, const std::string& what, TestChecks& check) {
    check(want == is, what + (want ? " should be drawn faint" : " should be drawn whole"));
}

std::string named(const Blocks::Block& b, const std::string& what) {
    return Blocks::blockName(b).toStdString() + "'s " + what;
}

// Each block's chip on the path, another selected: its stripe opaque, or faint (the chip drawn in a layer of its own)
void chips(SynthEditor& ed, PathBar& path, const Blocks::Path& blocks, const std::string& z, TestChecks& check) {
    for (int i = 0; i < Blocks::kCount; ++i) {
        ed.select(i == 0 ? 1 : 0);
        const juce::Image shot = path.createComponentSnapshot(path.getLocalBounds(), true, 1.0f);
        const auto laid = path.laidOut().blocks;
        if (laid.size() != (size_t)Blocks::kCount) {
            check(false, z + "path hasn't a chip a block");
            return;
        }
        const auto r = laid[(size_t)i].r;
        const bool isFaint = shot.getPixelAt(r.getX() + kStripeX, r.getCentreY()).getAlpha() < kOpaque;
        drawnAs(faintIn(ed, blocks[(size_t)i]), isFaint, z + named(blocks[(size_t)i], "chip on the path"), check);
    }
}

// The rack's panels: each COSM's by its block, the OSCs' and AMP whole
void rack(SynthEditor& ed, const Blocks::Path& blocks, const std::string& z, TestChecks& check) {
    const auto cosms = LayoutCheck::allOf<CosmPanel>(ed.drawing());
    check(cosms.size() == (size_t)Blocks::kCosms, z + "rack hasn't a COSM panel a COSM");
    for (size_t c = 0; c < cosms.size(); ++c) {
        const Blocks::Block& b = blocks[(size_t)Blocks::indexOf(Kind::cosm, (int)c)];
        drawnAs(faintIn(ed, b), faint(cosms[c]), z + named(b, "rack panel"), check);
    }
    for (OscPanel* osc : LayoutCheck::allOf<OscPanel>(ed.drawing())) drawnAs(false, faint(osc), z + "OSC panel", check);
    for (AmpPanel* amp : LayoutCheck::allOf<AmpPanel>(ed.drawing())) drawnAs(false, faint(amp), z + "AMP panel", check);
}

// Each block's views in the lower panel, the line while it is selected, and its tiles in the overviews
void lower(SynthEditor& ed, const Blocks::Path& blocks, const std::string& z, TestChecks& check) {
    LowerPanel& panel = ed.vc2() ? ed.vc2Synth().lower() : ed.lower();
    for (int i = 0; i < Blocks::kCount; ++i) {
        const Blocks::Block& b = blocks[(size_t)i];
        const bool want = faintIn(ed, b);
        for (juce::Component* c : { (juce::Component*)panel.envelopes(i), (juce::Component*)panel.lfo(i),
                                    (juce::Component*)panel.routes(i), (juce::Component*)&panel.details(i) })
            if (c != nullptr) drawnAs(want, faint(c), z + named(b, "views in the lower panel"), check);
        ed.select(i);
        const juce::Label& why = panel.why();
        const bool shown = why.isVisible() && why.getParentComponent() == &panel && !why.getBounds().isEmpty();
        check(shown == want, z + named(b, want ? "selection should say why it is faint"
                                               : "selection shows the line saying it is faint"));
        check(!want || why.getText().contains("COSM 1"), z + named(b, "line should say COSM 1 alone plays"));
    }
    for (Overview* o : { &panel.allEnvelopes(), &panel.allLfos() })
        for (int t = 0; t < o->tiles(); ++t) {
            const Blocks::Block& b = blocks[(size_t)o->blockOf(t)];
            drawnAs(faintIn(ed, b), faint(&o->drawing(t)), z + named(b, "tile in ENVELOPES or LFOs"), check);
            drawnAs(faintIn(ed, b), faint(&o->name(t)), z + named(b, "tile's name in ENVELOPES or LFOs"), check);
        }
}

}

void unheardChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    ed.showPage(Blocks::kSynthPage);
    const juce::String zoneId = vc2HostParamId(kCurrentZone, 0, 0);
    const int was = ed.vc2() ? Controls::paramValue(p.apvts, zoneId) : 0;
    for (int zone = 0; zone < (ed.vc2() ? Vc2Blocks::kZones : 1); ++zone) {
        if (ed.vc2()) {
            setParam(p, zoneId, (float)zone);
            ed.vc2Synth().refresh();
        }
        const Blocks::Path blocks = ed.vc2() ? Vc2Blocks::path(zone) : Blocks::kPath;
        const std::string z = ed.vc2() ? "the VC-2's zone " + std::to_string(zone + 1) + " " : "the V-Synth's ";
        if (PathBar* path = theOne<PathBar>(ed, "signal path", check)) chips(ed, *path, blocks, z, check);
        rack(ed, blocks, z, check);
        lower(ed, blocks, z, check);
    }
    if (ed.vc2()) {
        setParam(p, zoneId, (float)was);
        ed.vc2Synth().refresh();
    }
    ed.select(Blocks::kFirstSelected);
}
