// VSynthEmuEditorTest's checks of the VOCODER page's MIC SETTING card (UiVc2MicCard.h; v807): each type's rows and no
// other's, by the manual's names over rom.4's ranges, all in sight; every value of the EQ's lists worded, as many as
// rom.4's range has; a row, the type box, the name and the setting's box each moving the session's settings, and the card
// following a move from elsewhere; and the Effects off said on it.
#include "EditorTest.h"
#include "FxListRows.h"
#include "TestControls.h"
#include "TestSnapshot.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginProject.h"
#include "../Source/UiVc2MicCard.h"
#include "../Source/UiVc2VocoderPage.h"
#include <algorithm>
#include <set>

namespace {
constexpr int kTypeCount = 4, kLimit = 2, kLast = 7;
constexpr int kRowsOf[kTypeCount] = { 9, 14, 15, 11 };   // [MAN pp. 25, 26] with Pre Gain and the EQ's seven
constexpr int kLevelOf[kTypeCount] = { 0x51e, 0x509, 0x50e, 0x51f };   // [FW 0x8935a84e] the level sent for each
constexpr int kEqLists[] = { 0x511, 0x513, 0x514, 0x516 };

void typesShow(SynthEditor& ed, Vc2MicCard& card, const juce::File& pictures, TestChecks& check) {
    for (int type = 0; type < kTypeCount; ++type) {
        card.type().setSelectedItemIndex(type, juce::sendNotificationSync);
        const std::vector<XtFxParam> want = vc2MicRows(type);
        const std::string at = "the mic setting's type " + card.type().getText().toStdString() + ": ";
        check((int)want.size() == kRowsOf[type], at + std::to_string(want.size()) + " parameters");
        check(want[1].name == "Mic Level" && want[1].id == kLevelOf[type], at + "its Mic Level isn't its own");
        fxRowsAre(card.list(), want, check, at);
        const int high = card.list().getViewedComponent()->getHeight();
        check(high <= card.list().getHeight(), at + "its rows need scrolling");
        if (pictures == juce::File()) continue;
        check(writeSnapshot(ed, pictures.getChildFile("vc2-mic-" + juce::String(type) + ".png")), at + "no picture");
    }
}

// The EQ's lists: every value its own, none past the end of its list
void listsRead(TestChecks& check) {
    const std::vector<XtFxParam> rows = vc2MicRows(0);
    for (const int id : kEqLists) {
        const auto row = std::ranges::find(rows, id, &XtFxParam::id);
        const auto number = [id](int v) { return vc2MicText(id, v).getDoubleValue(); };
        bool rising = number(row->low) > 0.0;
        for (int v = row->low + 1; v <= row->high; ++v) rising = rising && number(v) > number(v - 1);
        check(rising, row->name + "'s list isn't one rising value each");
        check(number(row->high + 1) == 0.0, row->name + "'s list is longer than rom.4's");
    }
    check(vc2MicText(0x511, 6) == "200 Hz" && vc2MicText(0x514, 1) == "0.4", "the EQ's lists aren't the manual's");
    check(vc2MicText(0x512, 15) == "0 dB" && vc2MicText(0x512, 0) == "-15 dB", "the EQ's gains should read in dB");
}

void moves(Vc2MicCard& card, PluginVc2Mics& mics, TestChecks& check) {
    const auto on = [&mics] {
        const PluginVc2Mics::Now n = mics.now();
        return n.bank[(size_t)n.at];
    };
    card.setting().setSelectedItemIndex(kLast, juce::sendNotificationSync);
    check(mics.now().at == kLast && card.name().getText().toStdString() == on().name,
          "the setting's box should choose it and show its name");
    card.type().setSelectedItemIndex(kLimit, juce::sendNotificationSync);
    check(on().setting.at(kVc2MicType) == kLimit, "the type's box should move its type");
    juce::Slider* gain = fxRowsIn(card.list()).values.front();
    gain->setValue(gain->getMaximum(), juce::sendNotificationSync);
    check(on().setting.at(kVc2MicGain) == (int)gain->getMaximum(), "a row should move its parameter");
    mics.set(kVc2MicGain, 0);
    card.refresh();
    check(gain->getValue() == 0.0, "a row should follow a move from elsewhere");
    card.name().setText("Too long a name", juce::sendNotificationSync);
    check(on().name == "Too long" && card.name().getText() == "Too long", "the name should be kept, cut to eight");
}

// The browsed project's settings, as the button reads them; none browsed, and a project with none, say why
void readsProject(Vc2MicCard& card, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    PluginVc2Mics& mics = p.vc2Play().mics();
    const juce::Identifier key = modePatches(PluginMode::vc2).browsedKey;
    const juce::var was = p.apvts.state[key];
    const juce::File project = work.getChildFile("Card.vc2");
    const juce::File patch = project.getChildFile("Patch").getChildFile("001.p02");
    std::string why;
    p.apvts.state.removeProperty(key, nullptr);
    check(!card.readProject(&why) && !why.empty(), "with no project browsed the card should say so");
    check(patch.create().wasOk(), "the card's project should be made");
    p.apvts.state.setProperty(key, patch.getFullPathName(), nullptr);
    check(!card.readProject(&why) && !why.empty(), "a project with no mic settings should be said");
    const Vc2MicBank mine = mics.now().bank;
    check(mics.writeProject(project, &why), "the card's project should be given the settings: " + why);
    mics.rename("Other");
    card.refresh();
    check(card.name().getText() == "Other", "the card should show a name changed elsewhere");
    check(card.readProject(&why) && mics.now().bank == mine && card.name().getText() != "Other",
          "the card should read the browsed project's: " + why);
    p.apvts.state.setProperty(key, was, nullptr);
}

// Effects on or off, as the card's title says
void saysUnheard(Vc2MicCard& card, VSynthEmuProcessor& p, TestChecks& check, bool effects) {
    withParams(p, { { Params::kFxOn, effects ? 1.0f : 0.0f } }, [&] {
        card.refresh();
        const juce::String title = LayoutCheck::allOf<juce::Label>(card).front()->getText();
        check(title.contains("Effects are off") != effects, "the card should say it isn't heard with Effects off");
    });
}
} // namespace

void vc2MicCardChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                      TestChecks& check) {
    ed.showPage(Blocks::kVc2VocoderPage);
    auto* page = shownPage<Vc2VocoderPage>(ed, Blocks::kVc2VocoderPage, check);
    const auto cards = LayoutCheck::allOf<Vc2MicCard>(ed);
    check(cards.size() == 1, "the VOCODER page should have the MIC SETTING card");
    if (cards.size() != 1 || page == nullptr) return;
    Vc2MicCard& card = *cards.front();
    PluginVc2Mics& mics = p.vc2Play().mics();
    mics.begin();
    page->refresh();
    juce::ValueTree had("S");
    mics.toState(had);
    typesShow(ed, card, pictures, check);
    listsRead(check);
    moves(card, mics, check);
    readsProject(card, p, work, check);
    saysUnheard(card, p, check, true);
    saysUnheard(card, p, check, false);
    mics.fromState(had);
    card.refresh();
}
