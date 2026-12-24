#pragma once
// The PLAY page's CHORD MEMORY card (v809; research/UI_DESIGN_VC2.md, "PLAY"; the manual, pp. 18, 38): its Switch, Hold and
// Grid on the title, the twelve chords under it, a column a key name.  A column's name chooses it; a note is dragged up
// or down, and a double click turns it OFF or back on.  Or the chord is played: up to four keys, in their order, shown on
// the chosen column until STORE keeps them there; with KEEP on a key let go stays among them.
#include "PluginKeysHeard.h"
#include "UiPages.h"
#include "UiVc2ProjectCard.h"
#include "Vc2ChordMemory.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

// The keys played for a chord
class Vc2ChordEntry final {
public:
    void key(PluginKeysHeard::Key k);
    void setKeep(bool keep);   // off, the keys no longer down go
    void clear() { notes_.clear(); }
    const std::vector<uint8_t>& notes() const { return notes_; }

private:
    std::vector<uint8_t> notes_, down_;
    bool keep_ = false;
};

// The twelve chords drawn, the chosen one's column with the keys played for it over its own while there are any
class Vc2ChordGrid final : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kNameH = 18, kNoteH = 17, kHeight = kNameH + kNoteH * static_cast<int>(Vc2Chords::kNotes);
    static constexpr int kDragPx = 5;   // a drag's pixels a semitone
    Vc2ChordGrid();
    std::function<void(size_t name, size_t n, int note)> onNote;   // one moved
    std::function<void()> onChosen;
    void show(const Vc2Chords& chords, const std::vector<uint8_t>& entry);
    size_t chosen() const { return chosen_; }
    juce::Rectangle<int> nameBounds(size_t name) const;
    juce::Rectangle<int> noteBounds(size_t name, size_t n) const;
    juce::String noteText(size_t name, size_t n) const;   // as drawn
    bool heard(size_t name, size_t n) const;              // [FW] a chord ends at its first OFF: drawn faint from there
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    struct Cell {
        size_t name = 0, n = 0;
        bool note = false;   // on a note, not on a column's name
    };
    Cell cellAt(juce::Point<int> at) const;
    int noteAt(size_t name, size_t n) const;   // the one drawn there: the keys' played, or the chord's own
    bool entered(size_t name) const { return name == chosen_ && !entry_.empty(); }
    void choose(size_t name);
    Vc2Chords chords_;
    std::vector<uint8_t> entry_;
    size_t chosen_ = 0;
    Cell pressed_;
    int from_ = 0;   // the pressed note as the drag began
};

class Vc2ChordCard final : public Vc2ProjectCard {
public:
    explicit Vc2ChordCard(VSynthEmuProcessor& p);
    void refresh() override;
    void shown();   // the page in sight: only the keys played from now on are heard
    Vc2ChordGrid& grid() { return *grid_; }
    juce::Button& keep() { return *keep_; }
    juce::Button& storeButton() { return *store_; }

private:
    bool own() const override;
    bool readFrom(const juce::File& project, std::string* why) override;
    void store();
    Controls::Attached attached_;
    Vc2ChordEntry entry_;
    uint32_t heard_ = 0;
    juce::TextButton *hold_ = nullptr, *keep_ = nullptr, *store_ = nullptr;   // these and the grid: the card's own
    Vc2ChordGrid* grid_ = nullptr;
};
