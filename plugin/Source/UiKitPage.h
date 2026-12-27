#pragma once
// The ZONES page in Rhythm mode (v733; research/UI_DESIGN.md {#kit-page}), the XT's Setup screen [MAN p. 103]: a kit's 61
// keys as a graph of one amount of each (its tabs Level, Pan, MFX, Cho, Rev), a press on a key putting the panel on it;
// and the key's own card, its five knobs, what plays it, ‹ › to the keys beside it and Select Note by KBD, which takes
// the key played.  Every other page then edits that key's sound
#include "PluginKitKeys.h"
#include "UiCard.h"
#include "UiTabs.h"
#include "UiZonesPage.h"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

// The keys as bars, over a keyboard of them; a key whose OSCs are both off drawn faint
class KitGraph : public juce::Component {
public:
    std::function<void(int key)> onPick;
    // The keys, the one selected, and which amount, by `range`, its parameter; repainted on a change only
    struct Shown {
        std::vector<KitKey> keys;
        std::optional<int> selected;
        size_t amount = 0;
        const juce::RangedAudioParameter* range = nullptr;
        bool operator==(const Shown&) const = default;
    };
    void show(Shown shown);
    const Shown& shown() const { return shown_; }
    juce::Rectangle<int> column(int key) const;   // a key's, bar and keyboard
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    Shown shown_;
    void paintBar(juce::Graphics&, int key) const;
    void paintKey(juce::Graphics&, int key) const;
};

class KitPage : public juce::Component {
public:
    explicit KitPage(VSynthEmuProcessor& p);
    void refresh();   // the editor's tick while the page shows: a key played picked, and what has moved drawn
    KitGraph& graph() { return *graph_; }
    Tabs& amounts() { return *amounts_; }
    juce::Button& before() { return *before_; }
    juce::Button& after() { return *after_; }
    juce::ToggleButton& byKeyboard() { return *byKeyboard_; }
    juce::String saidOfKey() const { return says_->getText(); }
    void resized() override;
    void visibilityChanged() override;

private:
    VSynthEmuProcessor& processor_;
    std::unique_ptr<Card> kitCard_, keyCard_;
    KitGraph* graph_ = nullptr;
    Tabs* amounts_ = nullptr;
    juce::TextButton *before_ = nullptr, *after_ = nullptr;
    juce::ToggleButton* byKeyboard_ = nullptr;
    juce::Label* says_ = nullptr;
    int bodyH_ = 0;
    uint32_t heard_ = 0;            // the key played last as it was looked at
    std::optional<int> wanted_;     // a key picked, until the panel can go to it
    void pick(int key) { wanted_ = key; }
    void step(int by);
    void takePlayed();
    void showKey(std::optional<int> key);
};

// The V-Synth's ZONES page: the zones', or in Rhythm mode the kit's in its place
class KitZonesPage : public ZonesPage {
public:
    explicit KitZonesPage(VSynthEmuProcessor& p);
    void refreshKit();   // the editor's tick while the page shows
    KitPage& kit() { return kit_; }
    void resized() override;
    void visibilityChanged() override;

private:
    VSynthEmuProcessor& processor_;
    KitPage kit_;
    void showMode();
};
