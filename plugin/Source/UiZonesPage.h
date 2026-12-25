#pragma once
// D's ZONES page (research/UI_DESIGN.md, "The pages"; UI step 4): the 128 keys with each zone's range in its colour (the
// footer's), as a note picks its zone (xtZoneKeys); and a cell for each of the sixteen zones, made by index: its colour
// and name, its Range Upper as a bar to drag, the keys it plays, and what it plays (the processor's zonePlays) or why
// it is silent.  Drawn again when a split moves or a patch brings its zones.
#include "PluginProcessor.h"
#include "UiCard.h"
#include "UiFields.h"
#include "UiWatch.h"
#include "XtSynthZones.h"
#include <array>
#include <functional>
#include <memory>

// The keys and the zones' ranges on them
class ZoneKeys : public juce::Component {
public:
    int upper[kXtZones] = {};   // the splits as their parameters have them
    void paint(juce::Graphics&) override;
};

class ZoneCell : public juce::Component {
public:
    ZoneCell(Controls::State& state, int zone, const juce::String& upperId);
    Bar& upper() { return upper_; }
    void show(const XtZoneKeys& keys, const juce::String& plays);   // its keys and what it plays, drawn under the bar
    // v684: a press on it, off its bar, as its mode takes one (the V-Synth's: the panel to its zone), and its ring in its
    // colour while `lit` says its zone is the selected one, asked as it paints
    std::function<void(int zone)> onPick;
    std::function<bool(int zone)> lit;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    int zone_;
    Bar upper_;
    juce::String keys_, plays_;
};

class ZonesPage : public juce::Component, private juce::Value::Listener {
public:
    // A mode's page (v453): each zone's Range Upper, the session's property a patch's zones come in by, and what a zone
    // plays, from what the processor says of the patch's zones; the V-Synth's by default, the VC-2's (UiVc2Pages.cpp).
    // v684: a zone picked on its cell, the zone selected, and the property it changes by: the V-Synth's panel, none the
    // VC-2's
    struct Mode {
        std::function<juce::String(int zone)> upperId;
        juce::Identifier property;
        std::function<juce::String(VSynthEmuProcessor&, int zone)> plays;
        std::function<void(VSynthEmuProcessor&, int zone)> select = {};
        std::function<int(VSynthEmuProcessor&)> selected = {};
        juce::Identifier selectedProperty = {};
    };
    explicit ZonesPage(VSynthEmuProcessor& p);
    ZonesPage(VSynthEmuProcessor& p, Mode mode);
    ~ZonesPage() override;
    ZonesPage(const ZonesPage&) = delete;
    ZonesPage& operator=(const ZonesPage&) = delete;
    ZoneCell& cell(int zone) { return *cells_[(size_t)zone]; }
    void showCards(bool shown);   // v733: hidden while a kit's page takes their place (UiKitPage.h)
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    Mode mode_;
    std::unique_ptr<Card> keysCard_, zonesCard_;
    ZoneKeys* keys_ = nullptr;
    std::array<std::unique_ptr<ZoneCell>, kXtZones> cells_;
    juce::Value plays_;   // the processor's "zonePlays", to hear a patch's zones come in
    juce::Value selected_;   // v684: the mode's selected zone's property, to hear a switch
    Watch splits_;        // the sixteen Range Uppers
    void refresh();
    void valueChanged(juce::Value&) override { refresh(); }
};
