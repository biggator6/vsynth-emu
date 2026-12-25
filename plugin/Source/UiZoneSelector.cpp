// The panel's zone at the page bar's right end (UiZoneSelector.h, v684)
#include "UiZoneSelector.h"
#include "PluginKitKeys.h"
#include "PluginProcessor.h"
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
    after_.setEnabled(false);
    before_.setEnabled(false);
}

ZoneSelector::Shown ZoneSelector::ofPanel(VSynthEmuProcessor& p) {
    const bool free = !PluginZonePanel::busy(p);
    if (PluginKits::playing(p) == 0) {
        const int zone = p.panelZone();
        return { zone, 0, kXtZones - 1, "ZONE " + juce::String(zone + 1).paddedLeft('0', kDigits),
                 Footer::zoneColour(zone), free };
    }
    // a zone no key plays is before the first, so › goes to it
    const auto key = PluginKitKeys::current(p);
    return { key.value_or(kKitFirstKey - 1), kKitFirstKey, kKitLastKey, "KEY " + (key ? Ui::keyName(*key) : "-"),
             Footer::zoneColour(p.panelNumber() / kXtZones), free };
}

void ZoneSelector::ask(int step) {
    const int next = shown_.at + step;
    if (next >= shown_.first && next <= shown_.last && onSelect) onSelect(next);
}

void ZoneSelector::show(const Shown& shown, const juce::String& why) {
    if (shown == shown_) return;
    shown_ = shown;
    before_.setEnabled(shown.free && shown.at > shown.first);
    after_.setEnabled(shown.free && shown.at < shown.last);
    for (juce::TextButton* b : { &before_, &after_ }) b->setTooltip(shown.free ? juce::String() : why);
    repaint();
}

void ZoneSelector::resized() {
    auto r = getLocalBounds();
    before_.setBounds(r.removeFromLeft(kArrowW));
    after_.setBounds(r.removeFromRight(kArrowW));
}

void ZoneSelector::paint(juce::Graphics& g) {
    const auto label = getLocalBounds().reduced(kArrowW, 0);
    Ui::drawText(g, shown_.name, label,
                 { Look::sans(12.0f, "Bold", 0.1f), shown_.free ? shown_.colour : (juce::Colour)Look::muted,
                   juce::Justification::centred });
}
