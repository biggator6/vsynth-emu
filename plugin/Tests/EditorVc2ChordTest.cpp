// VSynthEmuEditorTest's checks of the PLAY page's CHORD MEMORY card (UiVc2Chords.h; v809): the twelve chords drawn as the
// session has them; a note dragged and double-clicked; the keys played shown on the chosen key's column and stored there
// in their order, four at most, with KEEP and without; keys played before the page is in sight not heard; a project's read;
// and what a Processor patch does to it said.
#include "EditorTest.h"
#include "TestBrowsed.h"
#include "TestControls.h"
#include "TestSnapshot.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/UiParts.h"
#include "../Source/UiVc2Chords.h"
#include "../Source/Vc2ChordSettings.h"
#include <algorithm>

namespace {
constexpr size_t kColumn = 4, kRow = 1;   // the column the test plays into, and a note of it
constexpr int kUp = 3, kOneKey = 64;      // semitones dragged; [FW] the column's own key, in octave 5
constexpr int kCategory = 0x12c, kProcessor = 10;

struct ChordCard {
    Vc2ChordCard& card;
    PluginVc2Play& play;
    TestChecks& check;

    std::array<uint8_t, Vc2Chords::kNotes> chord() const { return play.chords().now().chords.note[kColumn]; }
    void keys(std::initializer_list<int> notes, bool down) {
        for (const int note : notes) play.keys().heard(note, down);
        card.refresh();
    }
    juce::String column() const {
        juce::StringArray all;
        for (size_t n = 0; n < Vc2Chords::kNotes; ++n) all.add(card.grid().noteText(kColumn, n));
        return all.joinIntoString(" ");
    }
    void shows(const juce::String& want, const std::string& after) {
        const std::string is = column().toStdString();
        check(is == want.toStdString(), after + " the column should say " + want.toStdString() + ", not " + is);
    }
    void choose() { pressLift(card.grid(), card.grid().nameBounds(kColumn).getCentre()); }
    void setKeep(bool on) {
        card.keep().setToggleState(on, juce::dontSendNotification);
        card.keep().onClick();
    }
};

void drawn(ChordCard& c) {
    const Vc2Chords chords = c.play.chords().now().chords;
    bool alike = true;
    for (size_t name = 0; name < Vc2Chords::kNames; ++name)
        for (size_t n = 0; n < Vc2Chords::kNotes; ++n) {
            const int note = chords.note[name][n];
            const juce::String want = note < Vc2Chords::kOff ? Ui::keyName(note) : juce::String("OFF");
            alike = alike && c.card.grid().noteText(name, n) == want;
        }
    c.check(alike, "the card should show the session's chords");
}

// [FW 0x893030d0] The chord ends at its first OFF: what's under it is drawn as not heard
void endsAtOff(ChordCard& c) {
    for (size_t n = 0; n < Vc2Chords::kNotes; ++n) c.play.chords().set(kColumn, n, kOneKey);
    c.play.chords().set(kColumn, kRow, Vc2Chords::kOff);
    c.card.refresh();
    bool right = true;
    for (size_t n = 0; n < Vc2Chords::kNotes; ++n) right = right && c.card.grid().heard(kColumn, n) == (n < kRow);
    c.check(right, "a chord's notes from its first OFF on should be drawn as not heard");
}

// A drag up, and the double click that turns a note OFF and back on at its key
void moved(ChordCard& c) {
    c.play.chords().set(kColumn, kRow, kOneKey);
    c.card.refresh();
    const juce::Point<float> at = c.card.grid().noteBounds(kColumn, kRow).getCentre().toFloat();
    LayoutCheck::dragFrom(c.card.grid(), at, at.translated(0.0f, -static_cast<float>(kUp * Vc2ChordGrid::kDragPx)));
    c.check(c.chord()[kRow] == kOneKey + kUp, "a note dragged up should go up a semitone a step");
    c.check(c.card.grid().chosen() == kColumn, "and its key should be the chosen one");
    for (const int want : { Vc2Chords::kOff, kOneKey }) {
        c.card.grid().mouseDoubleClick(LayoutCheck::mouseAt(c.card.grid(), at, at));
        c.check(c.chord()[kRow] == want, "a double click should turn a note OFF, and one that's OFF on at its key");
    }
}

void playedIn(ChordCard& c) {
    c.setKeep(false);   // the layout's checks press every button
    c.choose();
    const auto was = c.chord();
    c.check(!c.card.storeButton().isEnabled(), "with no key played there's nothing to store");
    c.keys({ 72, 48 }, true);
    c.shows("C5 C3 OFF OFF", "with two keys held");
    c.keys({ 72 }, false);
    c.shows("C3 OFF OFF OFF", "with one let go");
    c.check(c.chord() == was, "and nothing is kept before Store");
    c.keys({ 48 }, false);
    c.setKeep(true);
    c.keys({ 67 }, true);
    c.keys({ 67 }, false);
    c.keys({ 60, 60, 64, 71, 50 }, true);
    c.shows("G4 C4 E4 B4", "with KEEP on and five keys played, one twice,");
    c.card.storeButton().onClick();
    const std::array<uint8_t, Vc2Chords::kNotes> want = { 67, 60, 64, 71 };
    c.check(c.chord() == want, "Store should keep the keys in the order they were played");
    c.keys({ 60, 64, 71, 50 }, false);
    for (const bool again : { true, false }) {   // a key let go: gone by the name's click, then by KEEP's turning off
        c.keys({ 55 }, true);
        c.keys({ 55 }, false);
        c.shows("G3 OFF OFF OFF", "with KEEP on and a key let go,");
        if (again) c.choose();
        else c.setKeep(false);
        c.shows("G4 C4 E4 B4", again ? "its name clicked again," : "KEEP turned off,");
    }
}

// Played with another page in sight
void unseen(ChordCard& c, SynthEditor& ed) {
    ed.showPage(Blocks::kVc2VocoderPage);
    c.play.keys().heard(40, true);
    ed.showPage(Blocks::kVc2PlayPage);
    c.card.refresh();
    c.check(!c.card.storeButton().isEnabled(), "keys played before the page shows shouldn't be in the chord");
    c.keys({ 40 }, false);
}

void chordsRead(ChordCard& c, VSynthEmuProcessor& p, const juce::File& work) {
    const juce::String grid = vc2HostParamId(kVc2ChordGrid, 0, 0);
    const juce::File project = work.getChildFile("ChordCard.vc2");
    const TestBrowsed browsed(p, project, c.check);
    std::string why;
    c.check(!c.card.readProject(&why) && !why.empty(), "a project with no chords should be said");
    const Vc2Chords mine = c.play.chords().now().chords;
    c.check(c.play.chords().writeProject(project, 1, &why), "the card's project should be given the chords: " + why);
    c.play.chords().set(kColumn, 0, 1);
    withParams(p, { { grid, 4.0f } }, [&] {
        c.check(c.card.readProject(&why) && c.play.chords().now().chords == mine,
                "the card should read the browsed project's: " + why);
        c.check(paramValue(p, grid) == 1.0f, "and its Grid");
    });
}

void saysNoChord(ChordCard& c, VSynthEmuProcessor& p) {
    const juce::String on = vc2HostParamId(kVc2ChordSwitch, 0, 0), category = vc2HostParamId(kCategory, 0, 0);
    for (const bool processor : { false, true })
        withParams(p, { { on, 1.0f }, { category, processor ? static_cast<float>(kProcessor) : 0.0f } }, [&] {
            c.card.refresh();
            const juce::String title = LayoutCheck::allOf<juce::Label>(c.card).front()->getText();
            c.check(title.contains("Processor") == processor, "the card should say a Processor patch plays no chord");
        });
}
} // namespace

void vc2ChordCardChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                        TestChecks& check) {
    ed.showPage(Blocks::kVc2PlayPage);
    const auto cards = LayoutCheck::allOf<Vc2ChordCard>(ed);
    check(cards.size() == 1, "the PLAY page should have the CHORD MEMORY card");
    if (cards.size() != 1) return;
    PluginVc2Chords& chords = p.vc2Play().chords();
    chords.begin();
    juce::ValueTree had("S");
    chords.toState(had);
    ChordCard c { *cards.front(), p.vc2Play(), check };
    c.card.refresh();
    drawn(c);
    endsAtOff(c);
    if (pictures != juce::File()) check(writeSnapshot(ed, pictures.getChildFile("vc2-chords.png")), "no picture");
    moved(c);
    playedIn(c);
    unseen(c, ed);
    chordsRead(c, p, work);
    saysNoChord(c, p);
    chords.fromState(had);
    c.card.refresh();
}
