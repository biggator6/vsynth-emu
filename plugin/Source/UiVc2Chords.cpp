// The PLAY page's CHORD MEMORY card: see UiVc2Chords.h (v809).  Its check is VSynthEmuEditorTest's
// (EditorVc2ChordTest.cpp).
#include "UiVc2Chords.h"
#include "PluginVc2Chords.h"
#include "PluginVc2Params.h"
#include "UiLook.h"
#include "UiParts.h"
#include "Vc2ChordSettings.h"
#include <algorithm>

namespace {
constexpr int kHoldW = 48, kKeepW = 48, kStoreW = 52, kGridW = 84;
constexpr int kOctave = 5;               // [FW] the chords are kept as the keys of octave 5 play them
constexpr int kTopNote = Vc2Chords::kOff - 1;
constexpr int kCategoryId = 0x12c, kProcessorFirst = 10;   // [FW 0x89303112] from this Patch Category on no chord plays
const char* const kTitle = "CHORD MEMORY";
const char* const kNoChord = "CHORD MEMORY (none in a Processor patch)";
// [FW 0x89301e10] the Grid's six steps, 480 ticks a quarter
const char* const kGrids = "Grid, the time from one note of the chord to the next: "
                           "0 an 8th, 1 an 8th triplet, 2 a 16th, 3 a 16th triplet, 4 a 32nd, 5 a 64th";
const char* const kHow = "Click a key's name to choose it, then play up to four keys and Store. "
                         "Or drag a note up or down; double-click it for OFF. "
                         "A chord ends at its first OFF.";

juce::String chordParam(int id) { return vc2HostParamId(id, 0, 0); }
int keyOfName(size_t name) { return kOctave * static_cast<int>(Vc2Chords::kNames) + static_cast<int>(name); }

void lightsWhenOn(juce::TextButton& b) {
    b.setClickingTogglesState(true);
    b.setColour(juce::TextButton::buttonOnColourId, Look::accent);
    b.setColour(juce::TextButton::textColourOnId, Look::onLit);
}
} // namespace

// ─── The keys played ──────────────────────────────────────────────────────────

void Vc2ChordEntry::key(PluginKeysHeard::Key k) {
    const auto note = static_cast<uint8_t>(k.note);
    std::erase(down_, note);
    if (k.down) {
        down_.push_back(note);
        const bool has = std::ranges::find(notes_, note) != notes_.end();
        if (!has && notes_.size() < Vc2Chords::kNotes) notes_.push_back(note);
    } else if (!keep_) {
        std::erase(notes_, note);
    }
}

void Vc2ChordEntry::setKeep(bool keep) {
    keep_ = keep;
    if (!keep) std::erase_if(notes_, [this](uint8_t note) { return std::ranges::find(down_, note) == down_.end(); });
}

// ─── The twelve chords ────────────────────────────────────────────────────────

Vc2ChordGrid::Vc2ChordGrid() { setTooltip(kHow); }

void Vc2ChordGrid::show(const Vc2Chords& chords, const std::vector<uint8_t>& entry) {
    if (chords_ == chords && entry_ == entry) return;
    chords_ = chords;
    entry_ = entry;
    repaint();
}

juce::Rectangle<int> Vc2ChordGrid::nameBounds(size_t name) const {
    constexpr int kGap = 4, kColumns = static_cast<int>(Vc2Chords::kNames);
    const int i = static_cast<int>(name), left = getWidth() * i / kColumns, right = getWidth() * (i + 1) / kColumns;
    return { left, 0, right - left - kGap, kNameH };
}

juce::Rectangle<int> Vc2ChordGrid::noteBounds(size_t name, size_t n) const {
    return nameBounds(name).withY(kNameH + kNoteH * static_cast<int>(n)).withHeight(kNoteH);
}

int Vc2ChordGrid::noteAt(size_t name, size_t n) const {
    if (!entered(name)) return chords_.note[name][n];
    return n < entry_.size() ? entry_[n] : Vc2Chords::kOff;
}

bool Vc2ChordGrid::heard(size_t name, size_t n) const {
    for (size_t k = 0; k <= n; ++k)
        if (noteAt(name, k) >= Vc2Chords::kOff) return false;
    return true;
}

juce::String Vc2ChordGrid::noteText(size_t name, size_t n) const {
    const int note = noteAt(name, n);
    return note >= Vc2Chords::kOff ? juce::String("OFF") : Ui::keyName(note);
}

void Vc2ChordGrid::paint(juce::Graphics& g) {
    constexpr float kRound = 3.0f, kText = 11.0f;
    const auto text = [&g](const juce::String& t, juce::Rectangle<int> r, const juce::Font& font, juce::Colour c) {
        g.setColour(c);
        g.setFont(font);
        g.drawText(t, r, juce::Justification::centred, false);
    };
    for (size_t name = 0; name < Vc2Chords::kNames; ++name) {
        const juce::Rectangle<int> head = nameBounds(name);
        const bool chosen = name == chosen_;
        Ui::fillRounded(g, head.reduced(0, 1).toFloat(), chosen ? Look::accent.now() : Look::raised.now(), kRound);
        const juce::String key = Ui::keyName(keyOfName(name)).dropLastCharacters(1);   // its octave left out
        text(key, head, Look::sans(kText, "Bold"), chosen ? Look::onLit.now() : Look::text.now());
        Ui::fillRounded(g, head.withY(kNameH).withHeight(kHeight - kNameH).toFloat(), Look::field, kRound);
        for (size_t n = 0; n < Vc2Chords::kNotes; ++n) {
            const juce::Colour lit = entered(name) ? Look::accent.now() : Look::text.now();
            text(noteText(name, n), noteBounds(name, n), Look::mono(kText), heard(name, n) ? lit : Look::muted.now());
        }
    }
}

Vc2ChordGrid::Cell Vc2ChordGrid::cellAt(juce::Point<int> at) const {
    const int column = at.x * static_cast<int>(Vc2Chords::kNames) / std::max(1, getWidth());
    const int name = std::clamp(column, 0, static_cast<int>(Vc2Chords::kNames) - 1);
    const int row = std::clamp((at.y - kNameH) / kNoteH, 0, static_cast<int>(Vc2Chords::kNotes) - 1);
    return { static_cast<size_t>(name), static_cast<size_t>(row), at.y >= kNameH };
}

void Vc2ChordGrid::choose(size_t name) {
    chosen_ = name;
    repaint();
    if (onChosen) onChosen();
}

void Vc2ChordGrid::mouseDown(const juce::MouseEvent& e) {
    pressed_ = cellAt(e.getPosition());
    if (!pressed_.note || pressed_.name != chosen_) choose(pressed_.name);
    const int note = chords_.note[pressed_.name][pressed_.n];
    from_ = note < Vc2Chords::kOff ? note : keyOfName(pressed_.name);   // one that's OFF comes in at its key
}

void Vc2ChordGrid::mouseDrag(const juce::MouseEvent& e) {
    const int up = -e.getDistanceFromDragStartY() / kDragPx;
    if (!pressed_.note || !onNote || (up == 0 && !e.mouseWasDraggedSinceMouseDown())) return;
    onNote(pressed_.name, pressed_.n, std::clamp(from_ + up, 0, kTopNote));
}

void Vc2ChordGrid::mouseDoubleClick(const juce::MouseEvent& e) {
    const Cell at = cellAt(e.getPosition());
    if (!at.note || !onNote) return;
    const bool off = chords_.note[at.name][at.n] >= Vc2Chords::kOff;
    onNote(at.name, at.n, off ? keyOfName(at.name) : Vc2Chords::kOff);
}

// ─── The card ─────────────────────────────────────────────────────────────────

Vc2ChordCard::Vc2ChordCard(VSynthEmuProcessor& p) : Vc2ProjectCard(p, kTitle, "chords") {
    toTitle(std::make_unique<Pages::TitleSwitch>(p.apvts, chordParam(kVc2ChordSwitch)), Pages::TitleSwitch::kWidth)
        .setTooltip("One key plays the chord of its name");
    hold_ = &press({ "Hold", kHoldW, "The chord goes on when its key is let go, until another key", {} });
    lightsWhenOn(*hold_);
    Controls::toggle(*hold_, p.apvts, chordParam(kVc2ChordHold), attached_);
    toTitle(std::make_unique<Pages::TitleBox>(p.apvts, chordParam(kVc2ChordGrid)), kGridW)
        .setTooltip(kGrids);
    store_ = &press({ "Store", kStoreW, "The keys played, kept as the chosen key's chord", [this] { store(); } });
    keep_ = &press({ "Keep", kKeepW, "Keys let go stay in the chord, so it can be played in one at a time", [this] {
                        entry_.setKeep(keep_->getToggleState());
                        refresh();
                    } });
    lightsWhenOn(*keep_);
    keep_->getProperties().set(Look::editorsOwn, true);   // how keys are taken in, no parameter
    pressToRead();
    grid_ = &setBody(std::make_unique<Vc2ChordGrid>());
    setOwnBodyHeight(Vc2ChordGrid::kHeight);
    grid_->onNote = [this](size_t name, size_t n, int note) {
        p_.vc2Play().chords().set(name, n, note);
        refresh();
    };
    grid_->onChosen = [this] {   // another key's chord begun, or the same one's again
        entry_.clear();
        refresh();
    };
    shown();
    refresh();
}

bool Vc2ChordCard::own() const { return p_.vc2Play().chords().now().own; }

bool Vc2ChordCard::readFrom(const juce::File& project, std::string* why) {
    const std::optional<int> grid = p_.vc2Play().chords().readProject(project, why);
    if (grid) Controls::setValue(p_.apvts, chordParam(kVc2ChordGrid), *grid);
    return grid.has_value();
}

void Vc2ChordCard::shown() {
    heard_ = p_.vc2Play().keys().count();
    entry_ = {};   // what was let go unseen is forgotten with the rest
    entry_.setKeep(keep_ != nullptr && keep_->getToggleState());
}

void Vc2ChordCard::store() {
    p_.vc2Play().chords().store(grid_->chosen(), entry_.notes());
    entry_.clear();
    refresh();
}

void Vc2ChordCard::refresh() {
    const PluginVc2Chords::Now n = p_.vc2Play().chords().now();
    heard_ = p_.vc2Play().keys().since(heard_, [this](PluginKeysHeard::Key k) { entry_.key(k); });
    for (juce::Component* c : std::initializer_list<juce::Component*> { keep_, grid_ }) c->setEnabled(n.ready);
    store_->setEnabled(n.ready && !entry_.notes().empty());
    grid_->show(n.chords, entry_.notes());
    if (!n.ready) return setHeading("CHORD MEMORY (waits for rom.4)");
    const bool on = Controls::paramValue(p_.apvts, chordParam(kVc2ChordSwitch)) != 0;
    const bool processor = Controls::paramValue(p_.apvts, chordParam(kCategoryId)) >= kProcessorFirst;
    setHeading(on && processor ? kNoChord : kTitle);
}
