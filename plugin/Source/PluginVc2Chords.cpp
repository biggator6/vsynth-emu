// The VC-2's twelve chords in the plugin: see PluginVc2Chords.h (v809).  Checked by VSynthEmuArpPluginTest
// (Vc2ChordsTest.cpp) and heard by VSynthEmuVc2PlayTest (Vc2PlayChords.cpp).
#include "PluginVc2Chords.h"
#include "PluginProjectFile.h"
#include "Vc2ChordSettings.h"
#include "Vc2SystemStore.h"
#include "XtFiles.h"
#include <algorithm>

namespace {
const juce::Identifier kChordsKey { "vc2Chords" };   // the session's: every note, a key name's four together from C
constexpr int kEveryNote = static_cast<int>(Vc2Chords::kNames * Vc2Chords::kNotes);

uint8_t chordNoteOf(int value) { return static_cast<uint8_t>(std::clamp(value, 0, Vc2Chords::kOff)); }

juce::String chordsText(const Vc2Chords& c) {
    juce::StringArray notes;
    for (const auto& chord : c.note)
        for (const uint8_t note : chord) notes.add(juce::String(note));
    return notes.joinIntoString(",");
}

// None for a text without every note
std::optional<Vc2Chords> chordsIn(const juce::String& text) {
    const juce::StringArray notes = juce::StringArray::fromTokens(text, ",", {});
    if (notes.size() != kEveryNote) return std::nullopt;
    Vc2Chords c;
    const juce::String* next = notes.begin();
    for (auto& chord : c.note)
        for (uint8_t& note : chord) note = chordNoteOf((next++)->getIntValue());
    return c;
}

// Where a session's Grid starts, rom.4's own
int startGrid() {
    int grid = 0;
    return vc2SystemDefault(kVc2ChordGrid, grid) ? grid : 0;
}
} // namespace

PluginVc2Chords::Now PluginVc2Chords::now() const {
    const std::lock_guard<std::mutex> hold(lock_);
    return now_;
}

void PluginVc2Chords::begin() {
    if (now().ready) return;
    const Vc2System* system = vc2SystemDefaults();
    if (system == nullptr) return;
    FileBytes file = factoryProjectFile(PluginMode::vc2, kVc2SystemFile);   // nothing held: the editor may be asking
    Vc2ChordsKept kept { vc2ChordsOf(*system), 0 };
    if (!vc2ChordsRead(file, kept)) file.clear();
    const std::lock_guard<std::mutex> hold(lock_);
    factory_ = kept.chords;
    file_ = std::move(file);
    if (!now_.own) now_.chords = factory_;
    now_.ready = true;
    ++now_.seq;
}

void PluginVc2Chords::put(const Vc2Chords& chords) {
    if (!now_.ready || now_.chords == chords) return;
    now_.chords = chords;
    now_.own = true;
    ++now_.seq;
}

void PluginVc2Chords::set(size_t name, size_t n, int note) {
    if (name >= Vc2Chords::kNames || n >= Vc2Chords::kNotes) return;
    const std::lock_guard<std::mutex> hold(lock_);
    Vc2Chords c = now_.chords;
    c.note[name][n] = chordNoteOf(note);
    put(c);
}

void PluginVc2Chords::store(size_t name, std::span<const uint8_t> notes) {
    if (name >= Vc2Chords::kNames || notes.empty()) return;
    const std::lock_guard<std::mutex> hold(lock_);
    Vc2Chords c = now_.chords;
    c.note[name].fill(chordNoteOf(Vc2Chords::kOff));
    std::ranges::copy(notes.first(std::min(notes.size(), Vc2Chords::kNotes)), c.note[name].begin());
    put(c);
}

std::optional<int> PluginVc2Chords::readProject(const juce::File& project, std::string* why) {
    Vc2ChordsKept kept;
    if (!vc2ChordsRead(projectFileBytes(project.getChildFile(kVc2SystemFile)), kept)) {
        const std::string name = project.getFileName().toStdString();
        if (why != nullptr) *why = name + " has no chords (" + kVc2SystemFile + ")";
        return std::nullopt;
    }
    const std::lock_guard<std::mutex> hold(lock_);
    now_.chords = kept.chords;
    now_.own = true;
    ++now_.seq;
    return kept.grid;
}

bool PluginVc2Chords::writeProject(const juce::File& project, int grid, std::string* why) const {
    Now n;
    FileBytes factory;
    {
        const std::lock_guard<std::mutex> hold(lock_);
        n = now_;
        factory = file_;
    }
    if (!n.own && grid == startGrid()) return true;
    const auto into = [&n, grid](FileBytes& file) {
        Vc2ChordsKept kept;
        if (!vc2ChordsRead(file, kept)) return false;
        if (n.own) kept.chords = n.chords;   // the Grid alone moved: the project's chords stay
        kept.grid = grid;
        return vc2ChordsPut(kept, file);
    };
    return putInProject(project.getChildFile(kVc2SystemFile), factory, into, "the chords", why);
}

void PluginVc2Chords::toState(juce::ValueTree& state) const {
    const Now n = now();
    if (n.own) state.setProperty(kChordsKey, chordsText(n.chords), nullptr);
    else state.removeProperty(kChordsKey, nullptr);
}

void PluginVc2Chords::fromState(const juce::ValueTree& state) {
    const std::optional<Vc2Chords> chords = chordsIn(state.getProperty(kChordsKey).toString());
    const std::lock_guard<std::mutex> hold(lock_);
    now_.own = chords.has_value();
    now_.chords = chords.value_or(factory_);
    ++now_.seq;
}
