// The VC-2's effect types' own parameters on its FX page: see UiVc2TypeCard.h (v801)
#include "UiVc2TypeCard.h"
#include "PluginVc2Params.h"
#include "UiControls.h"
#include "UiLook.h"
#include "UiVc2Text.h"
#include "Vc2FxTypes.h"
#include "Vc2Params.h"

namespace {

constexpr int kBlocksGroup = 1006, kBlocksW = 240;   // the block buttons' radio group, after the WAVE page's 1005
constexpr int kColumns = 3, kFollowHz = 5;
const char* const kBlockNames[] = { "MFX", "Chorus", "Reverb" };   // vc2FxBlocks' order, as FxPanel's

std::string typedText(const XtFxParam& p, int value) {
    return Vc2Text::editorText(p.id, value, p.low, p.high, nullptr).toStdString();
}

// A type's list: its typed IDs but Thru's and the Off types' one, which has no range
std::vector<XtFxParam> typeList(const Vc2FxType& type) {
    std::vector<XtFxParam> out;
    for (int id = type.first; id < type.first + type.count; ++id)
        if (const XtTypedDesc* d = vc2TypedDesc(id); d != nullptr && d->max > d->min)
            out.push_back({ id, vc2ParamName(id), d->min, d->max, d->def });
    return out;
}

}

Vc2TypeCard::Vc2TypeCard(VSynthEmuProcessor& p) : Card(kBlockNames[0]), p_(p) {
    auto blocks = std::make_unique<Ui::Segmented>(juce::StringArray(kBlockNames, (int)std::size(kBlockNames)),
                                                  kBlocksGroup, Look::cards());
    blocks->onChange = [this](int block) { showBlock(block); };
    toTitle(std::move(blocks), kBlocksW);
    FxParamList::Source source { [&p](int id, int fallback) { return p.vc2Play().fxParam(id, fallback); },
                                 [&p](int id, int value) { p.vc2Play().setFxParam(id, value); }, typedText };
    list_ = &setBody(std::make_unique<FxParamList>(Look::cards(), std::move(source), kColumns));
    refresh();
}

void Vc2TypeCard::showBlock(int block) {
    block_ = block;
    refresh();
}

void Vc2TypeCard::follow(bool on) {
    if (on) {
        refresh();
        startTimerHz(kFollowHz);
    } else {
        stopTimer();
    }
}

void Vc2TypeCard::refresh() {
    const auto blocks = vc2FxBlocks();
    if (blocks.empty()) return setHeading("rom.4 has the types' names and parameters");
    const Vc2FxBlock& block = blocks[(size_t)block_];
    const int on = Controls::paramValue(p_.apvts, vc2HostParamId(block.typeId, 0, 0));
    const int type = juce::jlimit(0, (int)block.types.size() - 1, on);
    if (block_ != shownBlock_ || type != shownType_) {
        shownBlock_ = block_;
        shownType_ = type;
        const Vc2FxType& t = block.types[(size_t)type];
        const std::vector<XtFxParam> params = typeList(t);
        list_->show(params);
        setHeading(juce::String(kBlockNames[block_]) + ": " + t.name + (params.empty() ? " (nothing to set)" : ""));
    }
    list_->follow();
}
