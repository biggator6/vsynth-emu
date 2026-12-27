// D's footer (UiFooter.h; UI step 1, its keys played from v201)
#include "UiFooter.h"
#include "PluginKitKeys.h"
#include "PluginParamIds.h"
#include "PluginVc2Params.h"
#include "UiBlockColours.h"
#include "UiControls.h"
#include "UiLook.h"
#include "UiParts.h"
#include <algorithm>
#include <array>
#include <ranges>

namespace {
constexpr int kOctave = 12, kWhitesPerOctave = 7, kBandH = 5, kBandGap = 2, kStatusGap = 10;
constexpr int kKeys = Footer::kWhiteKeys / kWhitesPerOctave * kOctave;   // every key the keyboard shows
constexpr float kBlackW = 0.6f, kBlackH = 0.6f;   // a black key: its share of a white key's width, of the keys' height
constexpr float kSoftest = 0.25f;                 // a press's velocity at a key's top edge; full at its bottom
constexpr int kChannel = 1;
constexpr int kVc2MonoPoly = 0x130, kVc2FirstUpper = 0x141, kVc2Zones = 2;   // [FW] the VC-2's, its zones 1 and 2
// Each semitone of an octave: the white key it is or follows, and whether it is black
constexpr int kWhiteOf[kOctave] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
constexpr bool kBlack[kOctave] = { false, true, false, true, false, false, true, false, true, false, true, false };
constexpr int kZoneBases = 3;   // the zones' first colours (UI_DESIGN.md, "The look"); zones past them take steps of them

bool isBlack(int key) { return kBlack[key % kOctave]; }

// Where a key's left edge is, in white keys from the keyboard's left
float whiteIndexOf(int key) {
    const int k = key - Footer::kLowKey;
    const int octave = k / kOctave, note = k % kOctave;
    return (float)(octave * kWhitesPerOctave + kWhiteOf[note]) + (kBlack[note] ? 0.65f : 0.0f);
}
}

Footer::~Footer() {
    letGo();
}

juce::Colour Footer::zoneColour(int zone) {
    const std::array<juce::Colour, kZoneBases> bases {
        Look::accent, Look::mod, Blocks::colourOf({ Blocks::Kind::mod, 0 }).value_or(Look::accent)
    };
    const juce::Colour base = bases[(size_t)(zone % kZoneBases)];
    const int step = zone / kZoneBases;   // lighter and darker by turns
    return step % 2 ? base.darker(0.25f * (float)(step + 1) / 2.0f) : base.brighter(Skins::worn().zoneLift * (float)step);
}

// The mode's (v453): the V-Synth's Keys and zones, or the VC-2 patch's Mono/Poly and its two zones' ranges (0x141 on)
void Footer::setVc2(bool vc2) {
    vc2_ = vc2;
    shown_.clear();
    refresh();
}

juce::String Footer::monoPolyId() const {
    return vc2_ ? vc2HostParamId(kVc2MonoPoly, 0, 0) : Params::kMonoPoly;
}

juce::String Footer::upperId(int zone) const {
    return vc2_ ? vc2HostParamId(kVc2FirstUpper + zone, 0, 0) : Params::zoneUpperId(zone);
}

int Footer::zones() const {
    return vc2_ ? kVc2Zones : processor_.patchZones();
}

void Footer::refresh() {
    juce::String now = Controls::currentText(processor_.apvts, monoPolyId());
    for (int zone = 0; zone < zones(); ++zone) now << '|' << Controls::paramValue(processor_.apvts, upperId(zone));
    for (const Band& b : bands())   // v684: the panel's zone, marked on its keys; v733: a kit's key
        if (b.marked) now << '#' << b.from << '-' << b.to;
    now << '#' << kit();
    if (now == shown_) return;
    shown_ = now;
    repaint();
}

// The keys' area: right of the status, under the zones' band
juce::Rectangle<float> Footer::keysArea() const {
    auto r = getLocalBounds().reduced(Look::inset, 0).withTrimmedTop(4).withTrimmedBottom(6);
    r.removeFromLeft(kStatusW + kStatusGap);
    return r.toFloat().withTrimmedTop((float)(kBandH + kBandGap));
}

juce::Rectangle<float> Footer::keyBounds(int key) const {
    const auto keys = keysArea();
    const float keyW = keys.getWidth() / (float)kWhiteKeys, x = keys.getX() + whiteIndexOf(key) * keyW;
    if (isBlack(key)) return { x, keys.getY(), keyW * kBlackW, keys.getHeight() * kBlackH };
    return { x, keys.getY(), keyW - 1.0f, keys.getHeight() };
}

std::optional<int> Footer::keyAt(juce::Point<float> at) const {
    const auto keys = std::views::iota(kLowKey, kLowKey + kKeys);
    for (const bool black : { true, false }) {
        const auto under = [&](int k) { return isBlack(k) == black && keyBounds(k).contains(at); };
        const auto it = std::ranges::find_if(keys, under);
        if (it != keys.end()) return *it;
    }
    return std::nullopt;
}

float Footer::velocityAt(int key, float y) const {
    const auto b = keyBounds(key);
    return kSoftest + (1.0f - kSoftest) * juce::jlimit(0.0f, 1.0f, (y - b.getY()) / b.getHeight());
}

void Footer::mouseDown(const juce::MouseEvent& e) {
    press(e.position);
}

void Footer::mouseDrag(const juce::MouseEvent& e) {
    if (keyAt(e.position) != held_) press(e.position);
}

void Footer::mouseUp(const juce::MouseEvent&) {
    letGo();
}

void Footer::press(juce::Point<float> at) {
    letGo();
    held_ = keyAt(at);
    if (!held_) return;
    processor_.sendFromEditor(juce::MidiMessage::noteOn(kChannel, *held_, velocityAt(*held_, at.y)));
    repaint(keyBounds(*held_).getSmallestIntegerContainer());
}

void Footer::letGo() {
    if (!held_) return;
    processor_.sendFromEditor(juce::MidiMessage::noteOff(kChannel, *held_));
    repaint(keyBounds(*held_).getSmallestIntegerContainer());
    held_.reset();
}

void Footer::paint(juce::Graphics& g) {
    g.fillAll(Look::header);
    Ui::fill(g, getLocalBounds().removeFromTop(1), Look::divider);
    const auto status = getLocalBounds().reduced(Look::inset, 0).withTrimmedTop(4).withTrimmedBottom(6)
                            .removeFromLeft(kStatusW);
    const juce::String keys = Controls::currentText(processor_.apvts, monoPolyId());
    const juce::String play = kit() != 0 ? "   Kit " + kitLabel(kit()) : "   Zones " + juce::String(zones());
    Ui::drawText(g, "Keys " + keys + play, status,
                 { Look::sans(11.0f), Look::label });
    const auto area = keysArea();
    const float keyW = area.getWidth() / (float)kWhiteKeys;
    paintZones(g, area.withY(area.getY() - (float)(kBandH + kBandGap)).withHeight((float)kBandH), keyW);
    paintKeys(g);
}

// The panel's zone's band outlined in the text's colour, outside its fill (v684)
void Footer::markBand(juce::Graphics& g, juce::Rectangle<float> band) {
    constexpr float kMarkW = 1.0f, kRadius = 2.0f;
    Ui::outlineRounded(g, band.expanded(kMarkW), Look::text, kRadius, kMarkW);
}

int Footer::kit() const {
    return vc2_ ? 0 : PluginKits::playing(processor_);
}

// Each zone's keys, from the one past the zone before it to its Range Upper, as the XT finds a note's zone; a kit's
// patches' octaves, then the key the panel is on
std::vector<Footer::Band> Footer::bands() const {
    std::vector<Band> made;
    int lower = 0;
    for (int zone = 0; kit() == 0 && zone < zones(); ++zone) {
        const int upper = Controls::paramValue(processor_.apvts, upperId(zone));
        made.push_back({ lower, upper, zoneColour(zone), !vc2_ && zone == processor_.panelZone() });
        lower = upper + 1;
    }
    if (kit() == 0) return made;
    for (int slot = 0; slot < kXtKitSlots; ++slot) {
        const int first = kKitFirstKey + slot * kOctave;
        const int last = slot + 1 < kXtKitSlots ? first + kOctave - 1 : kKitLastKey;
        made.push_back({ first, last, zoneColour(slot), false });
    }
    if (const auto key = PluginKitKeys::current(processor_))
        made.push_back({ *key, *key, zoneColour(processor_.panelNumber() / kXtZones), true });
    return made;
}

void Footer::paintZones(juce::Graphics& g, juce::Rectangle<float> band, float keyW) const {
    const int highKey = kLowKey + kKeys - 1;
    for (const Band& b : bands()) {
        const int from = juce::jmax(b.from, kLowKey), to = juce::jmin(b.to, highKey);
        if (from > to) continue;
        const float x0 = band.getX() + whiteIndexOf(from) * keyW;
        const float x1 = band.getX() + (whiteIndexOf(to) + 1.0f) * keyW;
        const juce::Rectangle<float> r { x0, band.getY(), juce::jmax(2.0f, x1 - x0 - 2.0f), band.getHeight() };
        Ui::fillRounded(g, r, b.colour, 2.0f);
        if (b.marked) markBand(g, r);
    }
}

// The white keys, then the black over them; the held one in the accent
void Footer::paintKeys(juce::Graphics& g) const {
    for (const bool black : { false, true })
        for (int k = kLowKey; k < kLowKey + kKeys; ++k) {
            if (isBlack(k) != black) continue;
            const juce::Colour face = held_ == k ? Look::accent : black ? Look::blackKey : Look::whiteKey;
            Ui::fillRounded(g, keyBounds(k), face, black ? 1.0f : 1.5f);
        }
}
