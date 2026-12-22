// VSynthEmuEditorTest's check of a COSM panel's display drawn as a filter's response (EditorTest.h; v692, on the user's
// report, 2026-12-08: the Q "seems to do the opposite. Higher values seem to flatten the displayed curve, when in
// reality it creates a peak at the cutoff value"): the display drawn and read back, its peak rising with the face's
// resonance knob and following its corner's knob, and no peak on a face with no resonance knob; in each mode, on its
// own faces
#include "EditorTest.h"
#include "TestControls.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiCosmPanel.h"
#include "../Source/UiLook.h"
#include "../Source/UiVc2Kinds.h"
#include "../Source/UiVc2SynthPage.h"
#include <algorithm>
#include <iterator>
#include <ranges>
#include <span>
#include <vector>

namespace {

constexpr int kAnyCosm = 0;      // example: one COSM, any (rackChecks' pass shows each panel is the same)
constexpr int kStroke = 2;       // rows past the curve's area the stroke may reach (UiCosmPanel.cpp's 1.8-pixel stroke)
constexpr int kEdge = 2;         // columns in from the left where the pass band is read, past the stroke's round start
constexpr int kFlat = 1;         // a rise of a pixel or less is no peak: the stroke's antialiasing
constexpr float kLow = 0.3f, kMiddle = 0.5f, kHigh = 0.7f;   // the corner's knob's places, of its whole turn

// A face drawn as a response: COSM Type's value, the knob its corner follows, the knob turned, and whether that knob is
// a resonance, which peaks
struct ResponseFace {
    float type;
    const char* name;
    const char* corner;
    const char* turned;
    bool peaks;
};
// The V-Synth's (PluginParamsCosm.cpp's COSM Type, Params::cosmId's names)
constexpr ResponseFace kVSynthFaces[] = {
    { 0.0f, "TVF", "Cutoff", "Reso", true },
    { 6.0f, "2nd Side Band", "Sb2Lpf", "Sb2Q", true },        // its Q its first knob, its LPF its second
    { 5.0f, "1st Side Band", "Sb1Hpf", "Sb1Lpf", false },     // its second knob an LPF: no resonance
};
// The VC-2's (UiVc2Text.cpp's kCosmTypes, UiVc2Rack.cpp's kCosmFaces' rows)
constexpr ResponseFace kVc2Faces[] = {
    { 10.0f, "VC-2's TVF", "97b", "978", true },
    { 7.0f, "VC-2's SBF2", "959", "958", true },
    { 6.0f, "VC-2's SBF1", "94a", "94b", false },
};

// A mode's COSM panel: the panel, its parameters' IDs by row, its switch's and Type's rows, its faces checked
struct Mode {
    CosmPanel& panel;
    std::function<juce::String(const char* row)> id;
    const char* switchRow;
    const char* typeRow;
    std::span<const ResponseFace> faces;
};

// The curve as drawn: its pass band's row (at the display's left), its highest row and the column it's in
struct Drawn {
    int passBand, top, topColumn;
    int rise() const { return passBand - top; }   // the peak's height over the pass band, in pixels
};

int distanceFromField(juce::Colour c) {
    const juce::Colour field = Look::field;
    return std::abs(c.getRed() - field.getRed()) + std::abs(c.getGreen() - field.getGreen()) +
           std::abs(c.getBlue() - field.getBlue());
}

// The panel drawn, and its curve read back: in each column the stroke's middle, the pixel farthest from the field
Drawn drawnCurve(CosmPanel& panel) {
    panel.refresh();
    const juce::Rectangle<int> area = panel.curveArea();
    const juce::Image shot = panel.createComponentSnapshot(panel.getLocalBounds(), true, 1.0f);
    const auto rows = std::views::iota(area.getY() - kStroke, area.getBottom() + kStroke);
    std::vector<int> curve;
    for (int x = area.getX(); x < area.getRight(); ++x)
        curve.push_back(*std::ranges::max_element(rows, {}, [&](int y) {
            return distanceFromField(shot.getPixelAt(x, y));
        }));
    const auto top = std::ranges::min_element(curve);
    return { curve[(size_t)kEdge], *top, area.getX() + (int)std::distance(curve.begin(), top) };
}

// The face shown, its corner's knob and the turned knob at those places of their whole turns, the curve read back
Drawn drawnAt(const Mode& m, VSynthEmuProcessor& p, const ResponseFace& f, float corner, float turned) {
    const auto at = [&](const char* row, float proportion) {
        return p.apvts.getParameter(m.id(row))->convertFrom0to1(proportion);
    };
    Drawn d {};
    const Settings s { { m.id(m.switchRow), 1.0f },
                       { m.id(m.typeRow), f.type },
                       { m.id(f.corner), at(f.corner, corner) },
                       { m.id(f.turned), at(f.turned, turned) } };
    withParams(p, s, [&] { d = drawnCurve(m.panel); });
    return d;
}

// A resonance knob: no peak at its bottom, a peak a quarter of the display tall at its top, and the peak to the right
// when the corner's knob is
void peaks(const Mode& m, VSynthEmuProcessor& p, const ResponseFace& f, TestChecks& check) {
    const std::string what = std::string("the ") + f.name + "'s display ";
    const int bottom = drawnAt(m, p, f, kMiddle, 0.0f).rise(), top = drawnAt(m, p, f, kMiddle, 1.0f).rise();
    check(bottom <= kFlat, what + "draws a peak of " + std::to_string(bottom) + " pixels with " + f.turned + " at 0");
    check(top >= m.panel.curveArea().getHeight() / 4,
          what + "peaks only " + std::to_string(top) + " pixels with " + f.turned + " at its top");
    const int left = drawnAt(m, p, f, kLow, 1.0f).topColumn, right = drawnAt(m, p, f, kHigh, 1.0f).topColumn;
    check(right > left, what + "peaks at column " + std::to_string(right) + " with " + f.corner + " higher, " +
                            std::to_string(left) + " lower: the peak doesn't follow its corner");
}

// A knob that is no resonance: no peak at its bottom or its top
void peakless(const Mode& m, VSynthEmuProcessor& p, const ResponseFace& f, TestChecks& check) {
    const int bottom = drawnAt(m, p, f, kMiddle, 0.0f).rise(), top = drawnAt(m, p, f, kMiddle, 1.0f).rise();
    const std::string said = std::string("the ") + f.name + "'s display, which has no resonance, peaks " +
                             std::to_string(bottom) + " and " + std::to_string(top) + " pixels with " + f.turned +
                             " at 0 and at its top";
    check(bottom <= kFlat && top <= kFlat, said);
}

// A mode's faces checked on its panel, the panel drawn again as its parameters were found
void responses(const Mode& m, VSynthEmuProcessor& p, TestChecks& check) {
    for (const ResponseFace& f : m.faces) f.peaks ? peaks(m, p, f, check) : peakless(m, p, f, check);
    m.panel.refresh();
}

// The mode's COSM panel the check draws on, said if there is none
CosmPanel* anyCosm(juce::Component& page, TestChecks& check) {
    const auto cosms = LayoutCheck::allOf<CosmPanel>(page);
    check(cosms.size() > (size_t)kAnyCosm, "no COSM panel to draw a response on");
    return cosms.size() > (size_t)kAnyCosm ? cosms[(size_t)kAnyCosm] : nullptr;
}

}

void cosmCurveChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    CosmPanel* panel = anyCosm(ed.drawing(), check);
    const auto id = [](const char* row) {
        return Params::cosmId(kAnyCosm, row);
    };
    if (panel != nullptr) responses({ *panel, id, "Switch", "Type", kVSynthFaces }, p, check);
}

void vc2CosmCurveChecks(SynthEditor& vc2, VSynthEmuProcessor& p, TestChecks& check) {
    vc2.showPage(Blocks::kSynthPage);
    CosmPanel* panel = anyCosm(vc2.vc2Synth(), check);
    const int zone = vc2.vc2Synth().zone();
    const auto id = [zone](const char* row) {
        return Vc2Blocks::param(zone, Blocks::Kind::cosm, kAnyCosm, row);
    };
    if (panel != nullptr) responses({ *panel, id, "462", "463", kVc2Faces }, p, check);   // UiVc2Rack.cpp's rows
}
