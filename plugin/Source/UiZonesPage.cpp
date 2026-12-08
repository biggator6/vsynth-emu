// D's ZONES page (UiZonesPage.h; UI step 4)
#include "UiZonesPage.h"
#include "PluginParamIds.h"
#include "UiFooter.h"
#include "UiLook.h"
#include "UiZoneStrip.h"

namespace {

constexpr int kStripH = 40, kOctaveH = 14, kKeysBodyH = kStripH + kOctaveH;
constexpr int kNameH = 18, kDotW = 10, kPerRow = kXtZones / 2, kTextH = 14, kPlaysLines = 3;

juce::StringArray splitIds(const ZonesPage::Mode& mode) {
    juce::StringArray ids;
    for (int z = 0; z < kXtZones; ++z) ids.add(mode.upperId(z));
    return ids;
}

// What zone `zone` plays: the panel's zone the panel's (zone 1 before v683); the others the patch's as the processor
// says, or silent with no patch's data
juce::String vsynthPlays(VSynthEmuProcessor& p, int zone) {
    if (zone == p.panelZone()) return "the panel";
    const juce::StringArray plays = p.zonePlays();
    return zone < plays.size() && plays[zone].isNotEmpty() ? plays[zone] : juce::String("no patch, silent");
}

ZonesPage::Mode vsynthZones() {
    return { [](int zone) { return Params::zoneUpperId(zone); }, "zonePlays", vsynthPlays };
}

}

// The strip in D's look: each zone's band in its colour, rounded, its number in the ground's colour
void ZoneKeys::paint(juce::Graphics& g) {
    const auto strip = getLocalBounds().removeFromTop(kStripH);
    Ui::fillRounded(g, strip.toFloat(), Look::field, 4.0f);
    const ZoneStripLook look { Footer::zoneColour,
                               { Look::sans(11.0f, "Bold"), Look::ground, juce::Justification::centred, false },
                               { Look::mono(10.0f), Look::label }, 3, 3.0f, kOctaveH };
    paintZoneStrip(g, strip, upper, look);
}

ZoneCell::ZoneCell(Controls::State& state, int zone, const juce::String& upperId)
    : zone_(zone), upper_(state, upperId, "Range Upper", Footer::zoneColour(zone)) {
    addAndMakeVisible(upper_);
}

void ZoneCell::show(const XtZoneKeys& keys, const juce::String& plays) {
    keys_ = keys.lo <= keys.hi ? Ui::keyName(keys.lo) + " - " + Ui::keyName(keys.hi) : juce::String("no keys");
    plays_ = plays;
    repaint();
}

// Its colour and name over its bar; under it its keys, and what it plays in up to three lines
void ZoneCell::paint(juce::Graphics& g) {
    Look::paintPanel(g, getLocalBounds(), false);
    auto r = getLocalBounds().reduced(10, 8);
    auto name = r.removeFromTop(kNameH);
    Ui::dot(g, name.withWidth(kDotW).toFloat().getCentre(), (float)kDotW, Footer::zoneColour(zone_));
    Ui::drawText(g, "ZONE " + juce::String(zone_ + 1), name.withTrimmedLeft(16),
                 { Look::sans(12.0f, "Bold"), Look::text });
    r.removeFromTop(Bar::kHeight + 6);
    Ui::drawText(g, keys_, r.removeFromTop(kTextH), { Look::mono(10.0f), Look::text });
    Ui::drawWrapped(g, plays_, r.withTrimmedTop(2), { Look::sans(11.0f), Look::muted }, kPlaysLines);
}

void ZoneCell::resized() {
    upper_.setBounds(getLocalBounds().reduced(10, 8).withTrimmedTop(kNameH).withHeight(Bar::kHeight));
}

ZonesPage::ZonesPage(VSynthEmuProcessor& p) : ZonesPage(p, vsynthZones()) {}

ZonesPage::ZonesPage(VSynthEmuProcessor& p, Mode mode)
    : processor_(p), mode_(std::move(mode)), splits_(p.apvts, splitIds(mode_), [this] { refresh(); }) {
    keysCard_ = std::make_unique<Card>("KEYS");
    keys_ = &keysCard_->setBody(std::make_unique<ZoneKeys>());
    zonesCard_ = std::make_unique<Card>("ZONES");
    addAndMakeVisible(*keysCard_);
    addAndMakeVisible(*zonesCard_);
    for (int z = 0; z < kXtZones; ++z) {
        cells_[(size_t)z] = std::make_unique<ZoneCell>(p.apvts, z, mode_.upperId(z));
        zonesCard_->addAndMakeVisible(*cells_[(size_t)z]);
    }
    plays_.referTo(p.apvts.state.getPropertyAsValue(mode_.property, nullptr));
    plays_.addListener(this);
    refresh();
}

ZonesPage::~ZonesPage() {
    plays_.removeListener(this);
}

// The splits from their parameters onto the map and the cells, with what each zone plays (none while the page is being
// made: the watch's first call comes before them)
void ZonesPage::refresh() {
    if (keys_ == nullptr || !cells_.back()) return;
    for (int z = 0; z < kXtZones; ++z) keys_->upper[z] = juce::roundToInt(splits_.value((size_t)z));
    keys_->repaint();
    for (int z = 0; z < kXtZones; ++z)
        cells_[(size_t)z]->show(xtZoneKeys(keys_->upper, z), mode_.plays(processor_, z));
}

// The keys across the top, then the zones' cells in two rows of eight
void ZonesPage::resized() {
    auto r = getLocalBounds().reduced(Look::inset);
    keysCard_->setBounds(r.removeFromTop(keysCard_->heightFor(kKeysBodyH)));
    r.removeFromTop(Look::gap);
    zonesCard_->setBounds(r);
    auto body = zonesCard_->getLocalBounds().reduced(Card::kPad).withTrimmedTop(Card::kTitleH + Card::kGap);
    const int w = (body.getWidth() - (kPerRow - 1) * Look::gap) / kPerRow;
    const int h = (body.getHeight() - Look::gap) / 2;
    for (int z = 0; z < kXtZones; ++z) {
        const int x = body.getX() + (z % kPerRow) * (w + Look::gap);
        const int y = body.getY() + (z / kPerRow) * (h + Look::gap);
        cells_[(size_t)z]->setBounds(x, y, w, h);
    }
}
