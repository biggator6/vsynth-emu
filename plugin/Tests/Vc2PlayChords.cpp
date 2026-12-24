// VSynthEmuVc2PlayTest's checks of the Multi Chord Memory in the plugin's part (v808; HARDWARE_FIRMWARE.md
// {#vc2-chord-memory}).  One key with the Switch on against the same part with it off, given the chord's notes by hand at
// the blocks the first played them in: bit for bit, so what's heard is the chord and not the key.  The notes a Grid step
// apart on the part's own clock, let go with the key, held past it by Hold and by the pedal, and none for a Processor
// patch's category.  The player's own frame-by-frame law is xt_vc2chord's, against rom.4.
#include "TestAllocations.h"
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PlayRig.h"
#include "../Source/Vc2ChordSettings.h"
#include "../Source/Vc2PatchFile.h"
#include "../Source/Vc2PatchStore.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

namespace {
constexpr int kPart = Vc2PartPlayer::kBlock;
constexpr int kPressed = 10, kReleased = 700, kSteps = 1100;   // blocks: 0.5 s held, 0.3 s after
constexpr int kKey = 62, kVelocity = 90, kPedal = 64;
constexpr int kStep1 = 0x4b7, kKeyVelocity = 0x4af, kCategory = 0x12c, kProcessor = 10;   // [FW] the patch's IDs
constexpr int kGrid = 5, kGridTicks = 30;                      // [FW] the shortest step
constexpr size_t kName = 2, kNotes = 3;                        // the key's name, D; three notes and an OFF
constexpr std::array<uint8_t, Vc2Chords::kNotes> kChord = { 50, 57, 66, Vc2Chords::kOff };
constexpr int kPluginBlocks = 15;                              // host blocks, past the chord's two steps of 60 ticks
constexpr int kMovedGrid = 4;                                  // not where rom.4's own system has it, 5
constexpr uint8_t kOn = 0x90, kLet = 0x80, kControl = 0xb0;

struct Asked {
    bool on = true, hold = false, pedal = false;
};

Vc2System chordSystem(const Asked& a) {
    Vc2System s = *vc2SystemDefaults();
    vc2SystemPut(s, Vc2SystemArea::kD, kVc2ChordSwitch, a.on ? 1 : 0);
    vc2SystemPut(s, Vc2SystemArea::kD, kVc2ChordHold, a.hold ? 1 : 0);
    vc2SystemPut(s, Vc2SystemArea::kSystem, kVc2ChordGrid, kGrid);
    for (size_t n = 0; n < kChord.size(); ++n)
        vc2SystemPut(s, Vc2SystemArea::kSystem, vc2ChordId(kName, n), kChord[n]);
    return s;
}

// A key pressed and let go; each block's sound, how many messages the part had with it, and its clock's ticks then
struct Heard {
    std::vector<float> out;
    std::array<long, kSteps> messages {};
    std::array<uint32_t, kSteps> ticks {};
    long allocations = 0;
};

template <class Hands>
Heard heard(const std::vector<uint8_t>& store, const Asked& asked, Hands hands) {
    const Vc2System system = chordSystem(asked);
    Vc2PartPlayer p(vc2Waves(), 44100.0, &system);
    p.patchGiven(store.data());
    Heard h;
    h.out.resize(static_cast<size_t>(2 * kPart * kSteps));
    std::array<float, kPart> in {}, l {}, r {};
    Allocations::take();
    for (int s = 0; s < kSteps; ++s) {
        for (int i = 0; i < kPart; ++i) in[static_cast<size_t>(i)] = vc2PlayInput(s * kPart + i, 0);
        const long had = p.counts().messages;
        {
            const CountingAllocations counting;
            hands(p, s);
            p.input(in.data(), nullptr, kPart);
            p.render(l.data(), r.data(), kPart);
        }
        const auto at = static_cast<size_t>(s);
        h.messages[at] = p.counts().messages - had;
        h.ticks[at] = p.part().clockObject.fed;
        std::ranges::copy(l, h.out.begin() + 2 * kPart * s);
        std::ranges::copy(r, h.out.begin() + 2 * kPart * s + kPart);
    }
    h.allocations = Allocations::take();
    return h;
}

Heard chord(const std::vector<uint8_t>& store, const Asked& asked) {
    return heard(store, asked, [&asked](Vc2PartPlayer& p, int s) {
        if (s == kPressed && asked.pedal) p.message(kControl, kPedal, 127);
        if (s == kPressed) p.message(kOn, kKey, kVelocity);
        if (s == kReleased) p.message(kLet, kKey, 0);
    });
}

// The blocks from `from` to `to` the part had messages in, one for each
std::vector<int> stepsPlayed(const Heard& h, int from, int to) {
    std::vector<int> at;
    for (int s = from; s < to; ++s)
        for (long k = 0; k < h.messages[static_cast<size_t>(s)]; ++k) at.push_back(s);
    return at;
}

// [FW 0x893025f0] a chord note's velocity: the key's, or Keyboard Velocity, by the pattern's first cell
uint8_t chordVelocity(const std::vector<uint8_t>& store) {
    const int own = xtStoreValue(vc2Store(), store, kKeyVelocity);
    const int cell = xtStoreValue(vc2Store(), store, kStep1);
    return static_cast<uint8_t>(std::max(1, (cell - 1) * (own > 0 ? own : kVelocity) / 127));
}

void grid(TestChecks& check, const Heard& played, const std::vector<int>& notes, const std::string& name) {
    const auto ticksAt = [&](size_t k) { return static_cast<int>(played.ticks[static_cast<size_t>(notes[k])]); };
    for (size_t n = 1; n < notes.size(); ++n) {
        const int apart = ticksAt(n) - ticksAt(n - 1);
        check(std::abs(apart - kGridTicks) <= 2, name + "a step should be 30 ticks, not " + std::to_string(apart));
    }
    check(notes[0] - kPressed <= 2, name + "the first note should come with the key");
}

void holds(TestChecks& check, const std::vector<uint8_t>& store, const std::string& name) {
    for (const Asked& held : { Asked { true, true, false }, Asked { true, false, true } }) {
        const Heard h = chord(store, held);
        const bool kept = stepsPlayed(h, kPressed, kReleased).size() == kNotes
                          && stepsPlayed(h, kReleased, kSteps).empty();
        check(kept, name + (held.hold ? "Hold" : "the pedal") + " should hold the notes, the part hearing them alone");
    }
}

// v809: the processor's own: the Switch, the Grid and the session's chords reaching its part, each by the messages the
// part had, and the keys sent it told to the editor
struct OnPlugin {
    VSynthEmuProcessor& p;
    // `sent` in the first block and a third of a second played; the messages the part had meanwhile
    long played(const std::vector<juce::MidiMessage>& sent) {
        p.vc2Play().tick();
        juce::AudioBuffer<float> buf(2, kVc2PlayBlock);
        const auto had = [this] { return p.vc2Play().player()->counts().messages; };
        const long before = had();
        for (int b = 0; b < kPluginBlocks; ++b) {
            buf.clear();
            juce::MidiBuffer midi;
            if (b == 0)
                for (const juce::MidiMessage& m : sent) midi.addEvent(m, 0);
            p.processBlock(buf, midi);
        }
        return had() - before;
    }
    long key() {
        const long notes = played({ juce::MidiMessage::noteOn(1, kKey, juce::uint8(kVelocity)) });
        played({ juce::MidiMessage::noteOff(1, kKey) });
        return notes;
    }
};

void onPlugin(TestChecks& check, const DiskPatch& patch, const juce::File& work) {
    const std::string name = patch.name + ", the plugin's Multi Chord Memory: ";
    const juce::File file = work.getChildFile(patch.name);
    writeTestFile(file, patch.bytes);
    const auto p = vc2Processor(check, file, 44100.0);
    const auto host = [&p](int id, int value) { setParam(*p, vc2HostParamId(id, 0, 0), static_cast<float>(value)); };
    PluginVc2Chords& chords = p->vc2Play().chords();
    OnPlugin on { *p };
    on.played({});
    chords.store(kName, std::span(kChord).first(kNotes));
    host(kVc2ChordGrid, kMovedGrid);
    check(on.played({}) == 0, name + "a chord or the Grid moved should send the part no message");
    check(on.key() == 1, name + "with the Switch off a key should be the part's own");
    host(kVc2ChordSwitch, 1);
    on.played({});
    const long all = on.key();
    check(all == static_cast<long>(kNotes), name + "a key should play the 3 notes stored, not " + std::to_string(all));
    chords.set(kName, 1, Vc2Chords::kOff);   // [FW] the chord ends at its first OFF
    const long fewer = on.key();
    check(fewer == 1, name + "its second note turned OFF should leave the first alone, not " + std::to_string(fewer));
    std::vector<int> keys;
    p->vc2Play().keys().since(0, [&keys](PluginKeysHeard::Key k) { keys.push_back(k.down ? k.note : -k.note); });
    check(keys == std::vector<int> { kKey, -kKey, kKey, -kKey, kKey, -kKey }, name + "the editor should hear each key");
}
} // namespace

void vc2PlayChordChecks(TestChecks& check, const DiskPatch& patch, const juce::File& work) {
    onPlugin(check, patch, work);
    const std::string name = patch.name + ", Multi Chord Memory: ";
    Vc2PatchFile read;
    check(vc2PatchRead(patch.bytes.data(), patch.bytes.size(), read), name + "should read");
    const Heard played = chord(read.store, {});
    const std::vector<int> notes = stepsPlayed(played, kPressed, kReleased);
    check(notes.size() == kNotes, name + "a key should play its 3 notes, not " + std::to_string(notes.size()));
    if (notes.size() != kNotes) return;
    grid(check, played, notes, name);
    const std::vector<int> ends = stepsPlayed(played, kReleased, kSteps);
    check(ends.size() == kNotes && ends.back() == kReleased, name + "the key let go should let the notes go");

    const uint8_t velocity = chordVelocity(read.store);
    const Heard byHand = heard(read.store, { false }, [&](Vc2PartPlayer& p, int s) {
        for (size_t n = 0; n < kNotes; ++n) {
            if (s == notes[n]) p.message(kOn, kChord[n], velocity);
            if (s == kReleased) p.message(kLet, kChord[n], 0);
        }
    });
    long differ = 0;
    for (size_t i = 0; i < played.out.size(); ++i) differ += played.out[i] != byHand.out[i] ? 1 : 0;
    check(differ == 0, name + std::to_string(differ) + " samples aren't the chord's played by hand");
    check(std::ranges::any_of(played.out, [](float x) { return x != 0.0f; }), name + "nothing heard");
    check(played.allocations == 0, name + std::to_string(played.allocations) + " allocations as it played");

    holds(check, read.store, name);
    vc2StorePut(read.store, kCategory, kProcessor);
    const Heard processor = chord(read.store, {});
    check(stepsPlayed(processor, kPressed, kSteps).empty(), name + "a Processor patch should play no chord");
}
