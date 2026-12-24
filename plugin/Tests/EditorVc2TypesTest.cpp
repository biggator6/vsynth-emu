// VSynthEmuEditorTest's checks of the VC-2's FX page's card of an effect type's own parameters (UiVc2TypeCard.h; v801):
// on each block's every type, the title its name, a row for each typed ID with a range, by rom.4's name, each with its
// value's text not cut short and no row over another or past the list; a type of none said so; a row moved, its ID moved
// in the patch, and a row following a move from elsewhere; the Type boxes' and the host's text rom.4's names.
#include "EditorTest.h"
#include "TestControls.h"
#include "TestSnapshot.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/UiVc2Text.h"
#include "../Source/UiVc2TypeCard.h"
#include "../Source/Vc2FxTypes.h"
#include "../Source/Vc2Params.h"
#include <algorithm>
#include <iterator>

namespace {

// The list's rows as they show: the names, and the sliders beside them
struct Shown {
    std::vector<juce::Label*> names;
    std::vector<juce::Slider*> values;
};
Shown shownIn(FxParamList& list) {
    Shown s;
    for (juce::Component* c : list.getViewedComponent()->getChildren()) {
        if (!c->isVisible()) continue;
        if (auto* l = dynamic_cast<juce::Label*>(c)) s.names.push_back(l);
        if (auto* v = dynamic_cast<juce::Slider*>(c)) s.values.push_back(v);
    }
    return s;
}

std::vector<int> settable(const Vc2FxType& t) {
    std::vector<int> ids;
    for (int id = t.first; id < t.first + t.count; ++id)
        if (const XtTypedDesc* d = vc2TypedDesc(id); d != nullptr && d->max > d->min) ids.push_back(id);
    return ids;
}

// A type's rows, by its table
void rowsAre(Vc2TypeCard& card, const Vc2FxType& type, TestChecks& check, const std::string& at) {
    const Shown s = shownIn(card.list());
    const std::vector<int> ids = settable(type);
    check(s.names.size() == ids.size() && s.values.size() == ids.size(),
          at + "shows " + std::to_string(s.values.size()) + " rows for " + std::to_string(ids.size()) + " IDs");
    if (s.names.size() != ids.size() || s.values.size() != ids.size()) return;
    const auto place = card.list().getViewedComponent()->getLocalBounds();
    for (size_t i = 0; i < ids.size(); ++i) {
        const std::string row = at + vc2ParamName(ids[i]) + ": ";
        const XtTypedDesc* d = vc2TypedDesc(ids[i]);
        const juce::Slider& v = *s.values[i];
        check(s.names[i]->getText().toStdString() == vc2ParamName(ids[i]), row + "the row's name isn't rom.4's");
        check(v.getMinimum() == d->min && v.getMaximum() == d->max, row + "the range isn't rom.4's");
        check(place.contains(s.names[i]->getBounds()) && place.contains(v.getBounds()), row + "past the list");
        check(!LayoutCheck::textCut(s.names[i]), row + "the name is cut short");
        check(!LayoutCheck::textCut(s.values[i]), row + "the value is cut short");
        for (size_t j = i + 1; j < ids.size(); ++j)
            check(!v.getBounds().intersects(s.values[j]->getBounds()), row + "over another row");
    }
}

// A block's type chosen: the card, the box's text and the host's
void typeShows(Vc2TypeCard& card, VSynthEmuProcessor& p, TestChecks& check, const Vc2FxBlock& block, size_t t) {
    const Vc2FxType& type = block.types[t];
    const juce::String typeId = vc2HostParamId(block.typeId, 0, 0), name(type.name);
    const std::string at = "VC-2 " + vc2ParamName(block.typeId) + " " + type.name + ": ";
    setParam(p, typeId, (float)t);
    card.refresh();
    rowsAre(card, type, check, at);
    const juce::String title = LayoutCheck::allOf<juce::Label>(card).front()->getText();
    check(title.contains(name) && title.contains("nothing to set") == settable(type).empty(),
          at + "the card's title says \"" + title.toStdString() + "\"");
    check(Controls::editorValueText(p.apvts, typeId, (int)t) == name, at + "its box says something else");
    check(p.apvts.getParameter(typeId)->getCurrentValueAsText() == name, at + "the host is told something else");
}

// The texts rom.4's routine has no format for, on their own scale: a Reverb Time in the seconds the driver takes, by the
// hall's of its range, and a new reverb's Room Size in metres, the fifth of its string's six
void scalesRead(TestChecks& check) {
    struct Row {
        int id, value;
        const char* text;
    };
    for (const Row& r : { Row { 0x8c0, 26, "3.00 sec" }, Row { 0x8d1, 26, "3.00 sec" }, Row { 0x8e3, 17, "1.50 sec" },
                          Row { 0x827, 4, "43 m" }, Row { 0x84a, 0, "22 m" }, Row { 0x856, 5, "48 m" },
                          Row { 0x862, 1, "26 m" } }) {
        const XtTypedDesc* d = vc2TypedDesc(r.id);
        const juce::String text = Vc2Text::editorText(r.id, r.value, d->min, d->max, nullptr);
        check(text == r.text, vc2ParamName(r.id) + " at " + std::to_string(r.value) + " should read " + r.text +
                                  ", it reads " + text.toStdString());
    }
}

// The first row moved, `id` its ID: the patch's, and the row following a move from elsewhere
void rowMoves(Vc2TypeCard& card, VSynthEmuProcessor& p, TestChecks& check, int id) {
    juce::Slider* row = shownIn(card.list()).values.front();
    const double to = row->getValue() == row->getMaximum() ? row->getMinimum() : row->getMaximum();
    row->setValue(to, juce::sendNotificationSync);
    check(p.vc2Play().fxParam(id, (int)to - 1) == (int)to, "a row moved should move its ID in the patch");
    const int other = (int)(to == row->getMaximum() ? row->getMinimum() : row->getMaximum());
    p.vc2Play().setFxParam(id, other);
    card.refresh();
    check((int)row->getValue() == other, "a row should follow its ID moved from elsewhere");
}

}

void vc2TypesChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    ed.showPage(Blocks::kVc2FxPage);
    const auto cards = LayoutCheck::allOf<Vc2TypeCard>(ed);
    const auto blocks = vc2FxBlocks();
    check(cards.size() == 1 && blocks.size() == kVc2FxBlocks, "the VC-2's FX page should have the types' card");
    if (cards.size() != 1 || blocks.empty()) return;
    scalesRead(check);
    Vc2TypeCard& card = *cards.front();
    for (size_t b = 0; b < blocks.size(); ++b) {
        const juce::String typeId = vc2HostParamId(blocks[b].typeId, 0, 0);
        withParams(p, { { typeId, 0.0f } }, [&] {
            card.showBlock((int)b);
            for (size_t t = 0; t < blocks[b].types.size(); ++t) typeShows(card, p, check, blocks[b], t);
        });
    }
    const Vc2FxBlock& mfx = blocks.front();
    withParams(p, { { vc2HostParamId(mfx.typeId, 0, 0), 1.0f } }, [&] {
        card.showBlock(0);
        rowMoves(card, p, check, settable(mfx.types[1]).front());
    });
}

// Every row's text at the ends, the default and the middles between, a line a row, to be read beside the pictures
static juce::String everyText() {
    juce::StringArray lines;
    for (const Vc2FxBlock& b : vc2FxBlocks())
        for (const Vc2FxType& t : b.types)
            for (const int id : settable(t)) {
                const XtTypedDesc* d = vc2TypedDesc(id);
                juce::StringArray said;
                for (const int v : { d->min, (d->min + d->def) / 2, d->def, (d->def + d->max) / 2, d->max })
                    said.add(juce::String(v) + "=" + Vc2Text::editorText(id, v, d->min, d->max, nullptr));
                const juce::String row = juce::String(t.name) + " | " + juce::String(vc2ParamName(id));
                lines.add(row + " | " + said.joinIntoString(", "));
            }
    return lines.joinIntoString("\n");
}

void vc2TypesSnapshots(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& dir, TestChecks& check) {
    check(dir.getChildFile("vc2-types.txt").replaceWithText(everyText()), "can't write vc2-types.txt");
    ed.showPage(Blocks::kVc2FxPage);
    const auto cards = LayoutCheck::allOf<Vc2TypeCard>(ed);
    const auto blocks = vc2FxBlocks();
    for (size_t b = 0; b < blocks.size() && !cards.empty(); ++b) {
        const auto most = std::ranges::max_element(blocks[b].types, {}, [](const Vc2FxType& t) { return t.count; });
        const auto type = (float)std::distance(blocks[b].types.begin(), most);
        withParams(p, { { vc2HostParamId(blocks[b].typeId, 0, 0), type } }, [&] {
            cards.front()->showBlock((int)b);
            const juce::File file = dir.getChildFile("vc2-types-" + juce::String((int)b) + ".png");
            check(writeSnapshot(ed, file), "can't write " + file.getFileName().toStdString());
        });
    }
    if (!cards.empty()) cards.front()->showBlock(0);
}
