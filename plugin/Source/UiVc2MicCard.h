#pragma once
// The VOCODER page's MIC SETTING card (v807; research/UI_DESIGN_VC2.md, "VOCODER"; the manual, pp. 24 to 26): on its
// title which of the eight settings is on, its name (a click to change it), its pre-effect's type and the project's
// settings read in; under it the type's own parameters and the EQ, by the manual's names, moved in the session's settings
// (PluginVc2Mics.h).  With the plugin's Effects off the mic goes round the chip, so nothing here is heard: said on the
// card.
#include "FxParamList.h"
#include "PluginProcessor.h"
#include "UiCard.h"
#include "UiParts.h"
#include <vector>

class Vc2MicCard final : public Card {
public:
    static constexpr int kHeight = 176;   // its title and five rows of the list, the longest type's in three columns
    explicit Vc2MicCard(VSynthEmuProcessor& p);
    void refresh();   // the settings as they stand: the page's timer
    FxParamList& list() { return *list_; }
    juce::ComboBox& setting() { return *setting_; }
    juce::ComboBox& type() { return *type_; }
    juce::Label& name() { return *name_; }
    // The browsed project's settings in for the session's, not asked first (the button asks where the session's go)
    [[nodiscard]] bool readProject(std::string* why = nullptr);   // false, and why

private:
    void askRead();
    void readOrSay();   // a window says why not
    VSynthEmuProcessor& p_;
    juce::ComboBox *setting_ = nullptr, *type_ = nullptr;   // these four and the list: the card's own
    juce::Label* name_ = nullptr;
    juce::TextButton* read_ = nullptr;
    FxParamList* list_ = nullptr;
    int shownType_ = -1;
};

// A type's rows, by rom.4's IDs under the manual's names; and a value as the card writes it
std::vector<XtFxParam> vc2MicRows(int type);
juce::String vc2MicText(int id, int value);
