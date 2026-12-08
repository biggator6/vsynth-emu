// The panel's zone at the page bar's right end (UiZoneSelector.h, v684)
#include "UiZoneSelector.h"
#include "UiFooter.h"
#include "UiLook.h"
#include "UiParts.h"
#include "XtSynthControls.h"

namespace {
constexpr int kArrowW = 22;
constexpr int kDigits = 2;   // ZONE 01 … ZONE 16
}

ZoneSelector::ZoneSelector() {
    setComponentID("zoneSelector");
    before_.setComponentID("zoneBefore");
    after_.setComponentID("zoneAfter");
    addAndMakeVisible(before_);
    addAndMakeVisible(after_);
    before_.onClick = [this] { ask(-1); };
    after_.onClick = [this] { ask(1); };
    after_.setEnabled(kXtZones > 1);
    before_.setEnabled(false);
}

void ZoneSelector::ask(int step) {
    const int next = zone_ + step;
    if (next >= 0 && next < kXtZones && onSelect) onSelect(next);
}

void ZoneSelector::show(int zone, bool free, const juce::String& why) {
    if (zone == zone_ && free == free_) return;
    zone_ = zone;
    free_ = free;
    before_.setEnabled(free && zone > 0);
    after_.setEnabled(free && zone < kXtZones - 1);
    before_.setTooltip(free ? juce::String() : why);
    after_.setTooltip(free ? juce::String() : why);
    repaint();
}

void ZoneSelector::resized() {
    auto r = getLocalBounds();
    before_.setBounds(r.removeFromLeft(kArrowW));
    after_.setBounds(r.removeFromRight(kArrowW));
}

void ZoneSelector::paint(juce::Graphics& g) {
    const auto label = getLocalBounds().reduced(kArrowW, 0);
    const juce::String text = "ZONE " + juce::String(zone_ + 1).paddedLeft('0', kDigits);
    Ui::drawText(g, text, label,
                 { Look::sans(12.0f, "Bold", 0.1f), free_ ? Footer::zoneColour(zone_) : Look::muted,
                   juce::Justification::centred });
}
