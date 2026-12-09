// The Structure's flow (UiStructureFlow.h; v695)
#include "UiStructureFlow.h"
#include "UiBlockColours.h"
#include "UiBlockKinds.h"
#include "UiLook.h"
#include "UiParts.h"
#include "XtToneMod.h"
#include <algorithm>
#include <array>
#include <ranges>

namespace {

using Line = StructureFlow::Line;
using Box = StructureFlow::Box;

constexpr int kBoxH = 14;      // a box's height
constexpr int kLineGap = 6;    // between the upper line's boxes and the lower's
constexpr int kLink = 10;      // between two columns, where the links are drawn
constexpr int kTextPad = 4;    // each side of a box's name
constexpr float kRadius = 3.0f;
constexpr float kNameSize = 9.0f;

// A step of the tone's order as the path's block it draws, and the buffer it works on: the first (OSC 1's, then the
// mix from MOD on) is the upper line, the second (OSC 2's) the lower; MOD joins them (XtSynthBlock.cpp's voiceRender)
struct StepBox {
    XtToneStep step;
    Blocks::Block block;
    Line line;
};
constexpr std::array<StepBox, 6> kSteps { {
    { XtToneStep::Osc1, { Blocks::Kind::osc, 0 }, Line::upper },
    { XtToneStep::Osc2, { Blocks::Kind::osc, 1 }, Line::lower },
    { XtToneStep::Mod, { Blocks::Kind::mod, 0 }, Line::joined },
    { XtToneStep::Cosm1, { Blocks::Kind::cosm, 0 }, Line::upper },
    { XtToneStep::Cosm2, { Blocks::Kind::cosm, 1 }, Line::upper },
    { XtToneStep::Cosm2OnOsc2, { Blocks::Kind::cosm, 1 }, Line::lower },
} };
constexpr Blocks::Block kAmp { Blocks::Kind::amp, 0 };   // after the order: the TVA (XtToneMod.h)

juce::Font nameFont() {
    return Look::sans(kNameSize, "Bold");
}

// Every box as wide as the widest name on the path
int boxWidth() {
    float widest = 0.0f;
    for (const Blocks::Block& b : Blocks::kPath)
        widest = std::max(widest, juce::GlyphArrangement::getStringWidth(nameFont(), Blocks::blockName(b)));
    return (int)std::ceil(widest) + 2 * kTextPad;
}

int columnsOf(const std::vector<Box>& boxes) {
    return std::ranges::max(boxes, {}, &Box::column).column + 1;
}

// The link from a box's right end to the next box's left, with an elbow when they're on different lines; on the pixels'
// middles, so each segment fills one row or column of pixels whole
void link(juce::Graphics& g, juce::Rectangle<int> from, juce::Rectangle<int> to) {
    constexpr float kMiddle = 0.5f;
    const float x0 = (float)from.getRight(), y0 = (float)from.getCentreY() + kMiddle;
    const float x1 = (float)to.getX(), y1 = (float)to.getCentreY() + kMiddle;
    const float elbow = (float)(to.getX() - kLink / 2) + kMiddle;
    juce::Path p;
    p.startNewSubPath(x0, y0);
    p.lineTo(elbow, y0);
    p.lineTo(elbow, y1);
    p.lineTo(x1, y1);
    g.strokePath(p, juce::PathStrokeType(1.0f));
}

}

std::vector<Box> StructureFlow::boxesOf(int structure) {
    std::vector<Box> boxes;
    std::array<int, 2> length {};   // the boxes on the upper line and the lower, before MOD
    int next = -1;                  // the joined line's next column, from MOD on
    for (const XtToneStep* st = xtToneOrder(std::clamp(structure, 0, kTypes - 1)); *st != XtToneStep::End; ++st) {
        const StepBox& s = *std::ranges::find(kSteps, *st, &StepBox::step);
        if (s.line == Line::joined) next = std::ranges::max(length);
        if (next >= 0) boxes.push_back({ s.block, next++, Line::joined });
        else boxes.push_back({ s.block, length[(size_t)s.line]++, s.line });
    }
    boxes.push_back({ kAmp, next, Line::joined });
    return boxes;
}

StructureFlow::StructureFlow(State& state, const juce::String& structureId)
    : state_(state), structureId_(structureId) {
    setInterceptsMouseClicks(false, false);
}

int StructureFlow::structure() const {
    const auto* v = state_.getRawParameterValue(structureId_);
    return v != nullptr ? std::clamp(juce::roundToInt(v->load()), 0, kTypes - 1) : 0;
}

int StructureFlow::widest() {
    int columns = 0;
    for (int type = 0; type < kTypes; ++type) columns = std::max(columns, columnsOf(boxesOf(type)));
    return columns * boxWidth() + (columns - 1) * kLink;
}

juce::Rectangle<int> StructureFlow::boxArea(const Box& b) const {
    const int top = (getHeight() - (2 * kBoxH + kLineGap)) / 2;
    const std::array<int, 3> lineY { top, top + kBoxH + kLineGap, top + (kBoxH + kLineGap) / 2 };
    return { b.column * (boxWidth() + kLink), lineY[(size_t)b.line], boxWidth(), kBoxH };
}

void StructureFlow::refresh() {
    const int now = structure();
    if (now == shown_) return;
    shown_ = now;
    repaint();
}

void StructureFlow::paint(juce::Graphics& g) {
    const std::vector<Box> boxes = boxesOf(structure());
    // The links first, under the boxes: along each line, and each branch's last box into MOD, the joined line's first
    g.setColour(Look::dim);
    const auto onLine = [&](Line line) {
        return boxes | std::views::filter([line](const Box& b) { return b.line == line; });
    };
    const Box& join = std::ranges::min(onLine(Line::joined), {}, &Box::column);
    for (Line line : { Line::upper, Line::lower, Line::joined }) {
        const Box* last = nullptr;
        for (const Box& b : onLine(line)) {
            if (last != nullptr) link(g, boxArea(*last), boxArea(b));
            last = &b;
        }
        if (last != nullptr && line != Line::joined) link(g, boxArea(*last), boxArea(join));
    }
    for (const Box& b : boxes) {
        const auto r = boxArea(b);
        Ui::fillRounded(g, r.toFloat(), Blocks::colourOf(b.block).value_or(Look::accent), kRadius);
        Ui::drawText(g, Blocks::blockName(b.block), r, { nameFont(), Look::ground, juce::Justification::centred });
    }
}
