// VSynthEmuEditorTest's check of the Structure's flow beside the path's Structure box (EditorTest.h; v695, the user's
// "yes, build it", 2026-12-09): each Structure Type's boxes in the columns and on the lines the XT Owner's Manual's
// charts put them (p. 44), drawn there in their blocks' colours as the parameter moves, between the path's last chip and
// the Structure label; and none on the VC-2's path, whose tone runs Type 1's path whatever its Structure
#include "EditorTest.h"
#include "TestControls.h"
#include "TestSnapshot.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiBlockColours.h"
#include "../Source/UiPath.h"
#include "../Source/UiVc2SynthPage.h"
#include <algorithm>
#include <array>
#include <ranges>

namespace {

using Line = StructureFlow::Line;
constexpr int kInside = 2;   // pixels in from a box's left end where its fill is read, clear of its edge and its name

// Where a block's box is: its column and its line
struct Place {
    int column;
    Line line;
    bool operator==(const Place&) const = default;
};
// [MAN] The XT Owner's Manual's charts, p. 44 (the PATCH Edit Com General screen): a Type a row, each block of the path
// in Blocks::kPath's order (OSC 1, OSC 2, MOD, COSM 1, COSM 2, AMP; the manual's TVA is the path's AMP)
using Chart = std::array<Place, Blocks::kCount>;
constexpr std::array<Chart, StructureFlow::kTypes> kCharts { {
    { { { 0, Line::upper }, { 0, Line::lower }, { 1, Line::joined },
        { 2, Line::joined }, { 3, Line::joined }, { 4, Line::joined } } },   // TYPE 1: both OSCs into MOD, then on
    { { { 0, Line::upper }, { 0, Line::lower }, { 2, Line::joined },
        { 1, Line::upper }, { 3, Line::joined }, { 4, Line::joined } } },    // TYPE 2: COSM 1 after OSC 1 alone
    { { { 0, Line::upper }, { 0, Line::lower }, { 2, Line::joined },
        { 1, Line::upper }, { 1, Line::lower }, { 3, Line::joined } } },     // TYPE 3: each OSC its own COSM
} };

std::string structureName(int type) {
    return "TYPE " + std::to_string(type + 1);
}

// A Type's boxes as the manual's chart has them: every block of the path once, at its column and on its line
void chartHeld(int type, TestChecks& check) {
    const auto boxes = StructureFlow::boxesOf(type);
    check(boxes.size() == Blocks::kPath.size(), structureName(type) + "'s flow hasn't a box for each block");
    for (const StructureFlow::Box& b : boxes) {
        const int at = Blocks::indexOf(b.block.kind, b.block.index);
        const bool placed = at >= 0 && kCharts[(size_t)type][(size_t)at] == Place { b.column, b.line };
        check(placed, structureName(type) + "'s " + Blocks::blockName(b.block).toStdString() +
                          " isn't where the manual's chart puts it");
    }
}

// The flow, once the path's refresh has run, repainted for the parameter's Type and drawn at it: each box filled in its
// block's colour where the layout puts it
void flowDrawnAt(PathBar& path, StructureFlow& flow, int type, TestChecks& check) {
    path.refresh();
    check(flow.shown() == type, "the path's refresh doesn't repaint the flow for " + structureName(type));
    const juce::Image shot = flow.createComponentSnapshot(flow.getLocalBounds(), true, 1.0f);
    for (const StructureFlow::Box& b : StructureFlow::boxesOf(type)) {
        const auto r = flow.boxArea(b);
        const std::string what = structureName(type) + "'s " + Blocks::blockName(b.block).toStdString() + " box";
        check(flow.getLocalBounds().contains(r), what + " is out of the flow's bounds");
        const auto colour = Blocks::colourOf(b.block);
        check(colour.has_value() && shot.getPixelAt(r.getX() + kInside, r.getCentreY()) == *colour,
              what + " isn't drawn in its block's colour");
        // linked: into it from the left past the first column, and out of it to the right but for AMP, the last
        const bool last = b.block.kind == Blocks::Kind::amp;
        check(b.column == 0 || shot.getPixelAt(r.getX() - kInside, r.getCentreY()) == Look::dim,
              what + " has no link into it");
        check(last || shot.getPixelAt(r.getRight() + kInside - 1, r.getCentreY()) == Look::dim,
              what + " has no link out of it");
    }
}

// The lines one above the other as the chart draws them, OSC 1's at the top, the joined one between, OSC 2's at the
// bottom, and the columns left to right
void flowGeometry(StructureFlow& flow, int type, TestChecks& check) {
    constexpr std::array<int, 3> kRank { 0, 2, 1 };   // Line's upper, lower, joined, from the top
    const auto boxes = StructureFlow::boxesOf(type);
    for (const StructureFlow::Box& a : boxes)
        for (const StructureFlow::Box& b : boxes) {
            const auto ra = flow.boxArea(a), rb = flow.boxArea(b);
            const std::string what = structureName(type) + "'s " + Blocks::blockName(a.block).toStdString() +
                                     " and " + Blocks::blockName(b.block).toStdString();
            check(a.column >= b.column || ra.getRight() < rb.getX(), what + " aren't left to right by column");
            check(kRank[(size_t)a.line] >= kRank[(size_t)b.line] || ra.getCentreY() < rb.getCentreY(),
                  what + " aren't top to bottom by line");
        }
}

int lastChipRight(const PathBar& path) {
    const PathBar::Chips chips = path.laidOut();
    int right = 0;
    for (const auto* list : { &chips.zones, &chips.blocks, &chips.vocoder, &chips.effects })
        for (const PathBar::Chip& c : *list) right = std::max(right, c.r.getRight());
    return right;
}

// Between the path's last chip and the Structure label, overlapping neither
void flowBetween(PathBar& path, StructureFlow& flow, const std::string& when, TestChecks& check) {
    const auto r = flow.getBounds();
    check(!r.isEmpty() && path.getLocalBounds().contains(r), "the flow isn't inside the path");
    check(r.getX() > lastChipRight(path), "the flow overlaps the path's chips " + when + " (the last ends at " +
                                              std::to_string(lastChipRight(path)) + ", the flow starts at " +
                                              std::to_string(r.getX()) + ")");
    check(r.getRight() < path.structureLabel().getX(), "the flow overlaps the Structure label");
}

// The parameters the chips' lines say: each OSC's switch, Type and Encode Type, MOD's, each COSM's, the TVA's Level and
// the effects' switches (UiPath.cpp's settings)
Settings chipsParams() {
    Settings s;
    for (int osc = 0; osc < Blocks::kOscs; ++osc)
        for (const juce::String& id : { Params::kOscSwitch, Params::kOscType, Params::kEncodeType })
            s.emplace_back(Params::oscId(osc, id), 0.0f);
    for (const juce::String& id : { Params::kModSwitch, Params::kModType, Params::kTvaLevel })
        s.emplace_back(id, 0.0f);
    for (int cosm = 0; cosm < Blocks::kCosms; ++cosm)
        for (const char* row : { "Switch", "Type" }) s.emplace_back(Params::cosmId(cosm, row), 0.0f);
    for (const char* id : { "fxMfxOn", "fxChoOn", "fxRevOn" }) s.emplace_back(id, 0.0f);
    return s;
}

// The chips at their widest (render-the-extremes): each parameter in turn set to the value that ends the last chip
// furthest right, twice over, as a switch's value decides what its Type shows
void widestChips(VSynthEmuProcessor& p, PathBar& path) {
    Settings s = chipsParams();
    for (int pass = 0; pass < 2; ++pass)
        for (auto& setting : s) {
            const auto range = p.apvts.getParameter(setting.first)->getNormalisableRange();
            int widest = -1;
            for (int v = juce::roundToInt(range.start); v <= juce::roundToInt(range.end); ++v)
                withParams(p, { { setting.first, (float)v } }, [&] {
                    if (const int right = lastChipRight(path); right > widest) {
                        widest = right;
                        setting.second = (float)v;
                    }
                });
            setParam(p, setting.first, setting.second);
        }
}

}

void structureFlowChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    ed.showPage(Blocks::kSynthPage);
    PathBar* path = theOne<PathBar>(ed, "signal path", check);
    StructureFlow* flow = path != nullptr ? path->flow() : nullptr;
    check(flow != nullptr, "the V-Synth's path has no Structure flow");
    if (flow == nullptr) return;
    flowBetween(*path, *flow, "as the editor opens", check);
    Settings was = chipsParams();   // what each was, put back after the widest
    for (auto& setting : was) setting.second = paramValue(p, setting.first);
    widestChips(p, *path);
    std::printf("structure flow: at their widest the chips end at %d, the flow starts at %d and ends at %d, the label "
                "starts at %d\n", lastChipRight(*path), flow->getX(), flow->getRight(), path->structureLabel().getX());
    flowBetween(*path, *flow, "at their widest", check);
    for (const auto& setting : was) setParam(p, setting.first, setting.second);
    for (int type = 0; type < StructureFlow::kTypes; ++type) {
        chartHeld(type, check);
        flowGeometry(*flow, type, check);
        withParams(p, { { Params::kStructure, (float)type } }, [&] { flowDrawnAt(*path, *flow, type, check); });
    }
    path->refresh();
}

void structureFlowSnapshots(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& dir, TestChecks& check) {
    ed.showPage(Blocks::kSynthPage);
    PathBar* path = theOne<PathBar>(ed, "signal path", check);
    for (int type = 0; type < StructureFlow::kTypes; ++type)
        withParams(p, { { Params::kStructure, (float)type } }, [&] {
            if (path != nullptr) path->refresh();
            const juce::String name = "synth-structure-" + juce::String(type + 1) + ".png";
            check(writeSnapshot(ed, dir.getChildFile(name)), "can't write " + name.toStdString());
        });
    if (path != nullptr) path->refresh();
}

void vc2StructureFlowChecks(SynthEditor& vc2, TestChecks& check) {
    vc2.showPage(Blocks::kSynthPage);
    check(vc2.vc2Synth().path().flow() == nullptr && LayoutCheck::allOf<StructureFlow>(vc2.drawing()).empty(),
          "the VC-2's path has a Structure flow: its tone runs Type 1's path whatever its Structure");
}
