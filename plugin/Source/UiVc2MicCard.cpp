// The VOCODER page's MIC SETTING card: see UiVc2MicCard.h (v807).  Its check is VSynthEmuEditorTest's
// (EditorVc2MicCardTest.cpp).
#include "UiVc2MicCard.h"
#include "PluginParamIds.h"
#include "PluginProject.h"
#include "UiControls.h"
#include "UiLook.h"
#include "UiVc2Text.h"
#include "Vc2Params.h"
#include "XtFiles.h"
#include <algorithm>
#include <iterator>
#include <span>

namespace {
constexpr int kReadW = 104, kTypeW = 96, kNameW = 88, kSettingW = 56, kColumns = 3, kRun = 1;
const char* const kTitle = "MIC SETTING";
const char* const kUnheard = "MIC SETTING (not heard: Effects are off)";

struct MicRow {
    int id;
    const char* name;
};
// [MAN pp. 25, 26] Each type's parameters in the manual's order, its MIC LEVEL first: a level of its own a type [FW]
constexpr MicRow kOff[] = { { 0x51e, "Mic Level" } };
constexpr MicRow kComp[] = { { 0x509, "Mic Level" }, { 0x50f, "NS Threshold" }, { 0x510, "NS Release" },
                             { 0x506, "Comp Gain" }, { 0x507, "Comp Attack" },  { 0x508, "Comp Release" } };
constexpr MicRow kLimit[] = { { 0x50e, "Mic Level" },     { 0x50f, "NS Threshold" }, { 0x510, "NS Release" },
                              { 0x50b, "Lim Threshold" }, { 0x50c, "Lim Attack" },   { 0x50d, "Lim Release" },
                              { 0x50a, "Lim Ratio" } };
constexpr MicRow kSuppress[] = { { 0x51f, "Mic Level" }, { 0x50f, "NS Threshold" }, { 0x510, "NS Release" } };
constexpr std::span<const MicRow> kTypes[] = { kOff, kComp, kLimit, kSuppress };   // [FW] the type's order
constexpr MicRow kEveryType[] = { { 0x511, "EQ Low Freq" }, { 0x512, "EQ Low Gain" }, { 0x513, "EQ Mid Freq" },
                                  { 0x514, "EQ Mid Q" },    { 0x515, "EQ Mid Gain" }, { 0x516, "EQ High Freq" },
                                  { 0x517, "EQ High Gain" } };

// [MAN p. 25] The EQ's lists, a value each, as many as rom.4's ranges have.  Its own routine writes the place in the
// list for them ("6 Hz"), as it does for the patch EQ's
constexpr MicRow kLists[] = {
    { 0x511, "50 63 80 100 125 160 200 250 315 400 500 630 800 1000 1250 1600 2000 2500 3150 4000" },
    { 0x513, "50 63 80 100 125 160 200 250 315 400 500 630 800 1000 1250 1600 2000 2500 3150 4000 5000 6300 8000 10000 "
             "12500 16000 20000" },
    { 0x514, "0.3 0.4 0.6 0.8 1.0 1.5 2.0 2.5 3.0 3.5 4.0 5.0 6.0 7.0 8.0 10.0 12.0 14.0 16.0 18.0 20.0" },
    { 0x516, "2000 4000 5000 6300 8000 10000 12500 16000 20000" },
};
constexpr int kQ = 0x514;   // the list with no unit

XtFxParam micParam(const MicRow& n) {
    const XtParamDesc* d = vc2ParamDesc(n.id);
    if (d == nullptr) return { n.id, n.name, 0, 1, 0 };
    return { n.id, n.name, d->min - d->centre, d->max - d->centre, d->def - d->centre };
}
} // namespace

std::vector<XtFxParam> vc2MicRows(int type) {
    std::vector<XtFxParam> rows { micParam({ kVc2MicGain, "Pre Gain" }) };
    const std::span<const MicRow> own = kTypes[(size_t)std::clamp(type, 0, (int)std::size(kTypes) - 1)];
    for (const std::span<const MicRow> some : { own, std::span<const MicRow>(kEveryType) })
        std::ranges::transform(some, std::back_inserter(rows), micParam);
    return rows;
}

juce::String vc2MicText(int id, int value) {
    if (const auto* list = std::ranges::find(kLists, id, &MicRow::id); list != std::end(kLists)) {
        const juce::String at = juce::StringArray::fromTokens(list->name, " ", {})[value];
        return id == kQ ? at : at + " Hz";
    }
    const XtFxParam p = micParam({ id, "" });
    return Vc2Text::editorText(id, value, p.low, p.high, nullptr);
}

Vc2MicCard::Vc2MicCard(VSynthEmuProcessor& p) : Card(kTitle), p_(p) {
    PluginVc2Mics& mics = p_.vc2Play().mics();
    read_ = &toTitle(std::make_unique<juce::TextButton>("Read project's"), kReadW);
    read_->setTooltip("The browsed project's eight mic settings in for these");
    read_->onClick = [this] { askRead(); };
    type_ = &toTitle(std::make_unique<juce::ComboBox>(), kTypeW);
    type_->setTooltip("The pre-effect: NS is the noise suppressor");
    type_->onChange = [this, &mics] {
        mics.set(kVc2MicType, type_->getSelectedItemIndex());
        refresh();
    };
    name_ = &toTitle(std::make_unique<juce::Label>(), kNameW);
    Look::setTextLook(*name_, Look::sans(11.0f), Look::text, juce::Justification::centredLeft);
    name_->setTooltip("The setting's name, eight characters: click to change it");
    name_->setEditable(true);
    name_->onTextChange = [this, &mics] {
        mics.rename(name_->getText().toStdString());
        refresh();
    };
    setting_ = &toTitle(std::make_unique<juce::ComboBox>(), kSettingW);
    for (int n = 1; n <= (int)kVc2MicSettings; ++n) setting_->addItem(juce::String(n), n);
    setting_->setTooltip("Which of the eight mic settings is on");
    setting_->onChange = [this, &mics] {
        mics.choose(setting_->getSelectedItemIndex());
        refresh();
    };
    for (juce::ComboBox* box : { setting_, type_ }) box->getProperties().set(Look::editorsOwn, true);
    const auto get = [&mics](int id, int) {
        const PluginVc2Mics::Now n = mics.now();
        return n.bank[(size_t)n.at].setting.at(id);
    };
    const auto text = [](const XtFxParam& row, int value) { return vc2MicText(row.id, value).toStdString(); };
    FxParamList::Source source { get, [&mics](int id, int value) { mics.set(id, value); }, text };
    list_ = &setBody(std::make_unique<FxParamList>(Look::cards(), std::move(source), kColumns));
    refresh();
}

void Vc2MicCard::refresh() {
    const PluginVc2Mics::Now n = p_.vc2Play().mics().now();
    const std::initializer_list<juce::Component*> all { setting_, type_, name_, read_, list_ };
    for (juce::Component* c : all) c->setEnabled(n.ready);
    if (!n.ready) return setHeading("MIC SETTING (waits for rom.4)");
    setHeading(Controls::paramValue(p_.apvts, Params::kFxOn) != 0 ? kTitle : kUnheard);
    const Vc2MicNamed& on = n.bank[(size_t)n.at];
    const int type = on.setting.at(kVc2MicType);
    if (type_->getNumItems() == 0)
        for (int t = 0; t < (int)std::size(kTypes); ++t) type_->addItem(vc2MicText(kVc2MicType, t), t + 1);
    setting_->setSelectedItemIndex(n.at, juce::dontSendNotification);
    type_->setSelectedItemIndex(type, juce::dontSendNotification);
    if (!name_->isBeingEdited()) name_->setText(on.name, juce::dontSendNotification);
    if (type != shownType_) {
        shownType_ = type;
        list_->show(vc2MicRows(type));
    }
    list_->follow();
}

bool Vc2MicCard::readProject(std::string* why) {
    const ModePatches& kind = modePatches(PluginMode::vc2);
    const juce::String browsed = p_.apvts.state[kind.browsedKey].toString();
    if (browsed.isEmpty()) return xtfile::fail(why, "No project's patch is browsed.");
    const bool read = p_.vc2Play().mics().readProject(projectOf(juce::File(browsed), kind.extension).project, why);
    refresh();
    return read;
}

void Vc2MicCard::readOrSay() {
    std::string why;
    if (readProject(&why)) return;
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Not read", juce::String(why));
}

void Vc2MicCard::askRead() {
    if (!p_.vc2Play().mics().now().own) return readOrSay();
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::QuestionIcon, "Read the project's mic settings",
        "The browsed project's eight mic settings take the place of this session's.  This can't be undone.", "Read",
        "Cancel");
    juce::AlertWindow::showAsync(options, [card = juce::Component::SafePointer<Vc2MicCard>(this)](int result) {
        if (result == kRun && card != nullptr) card->readOrSay();
    });
}
