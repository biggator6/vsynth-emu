// D's page bar (UiPageBar.h; UI step 1)
#include "UiPageBar.h"
#include "UiBlocks.h"
#include "UiLook.h"
#include "UiParts.h"

namespace {
// v684: shorter, for the panel's zone beside it ("on the path or in the rack" was the part left out)
const char* const kHint = "Click a block: its envelopes, LFO and routes open below";
constexpr int kKeyboardW = 100, kSwitchH = 24, kRightGap = 16;
constexpr int kZoneW = 120;   // ‹ ZONE 16 › (v684)

template <size_t N>
juce::StringArray pageNames(const std::array<const char*, N>& pages) {
    juce::StringArray names;
    for (const char* name : pages) names.add(name);
    return names;
}
}

PageBar::PageBar()
    : Tabs(pageNames(Blocks::kPages), { Look::sans(12.0f, "Bold", 0.1f), 16, 14 }) {
    setComponentID("pages");
    keyboard_.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(keyboard_);
    addAndMakeVisible(zone_);
}

void PageBar::showVc2(bool vc2) {
    setNames(vc2 ? pageNames(Blocks::kVc2Pages) : pageNames(Blocks::kPages));
    zone_.setVisible(!vc2);
}

void PageBar::resized() {
    auto r = getLocalBounds().withTrimmedRight(kRightGap);
    keyboard_.setBounds(r.removeFromRight(kKeyboardW).withSizeKeepingCentre(kKeyboardW, kSwitchH));
    r.removeFromRight(kRightGap);
    zone_.setBounds(r.removeFromRight(kZoneW).withSizeKeepingCentre(kZoneW, kSwitchH));
}

void PageBar::showLine(const juce::String& line) {
    if (line == line_) return;
    line_ = line;
    repaint();
}

void PageBar::paint(juce::Graphics& g) {
    g.fillAll(Look::ground);
    Ui::fill(g, getLocalBounds().removeFromBottom(1), Look::divider);
    Tabs::paint(g);
    const auto r = tabs();
    if (r.empty() || (line_.isEmpty() && chosen() != Blocks::kSynthPage)) return;
    const int right = zone_.isVisible() ? zone_.getX() : keyboard_.getX();   // v684: left of the panel's zone
    const auto hint = getLocalBounds().withLeft(r.back().getRight() + 24).withRight(right - kRightGap);
    const bool said = line_.isNotEmpty();
    Ui::drawText(g, said ? line_ : juce::String(kHint), hint,
                 { Look::sans(11.0f), said ? Look::accent : Look::muted, juce::Justification::centredRight });
}
