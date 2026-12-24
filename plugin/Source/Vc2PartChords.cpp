// The Multi Chord Memory in front of the plugin's part: see Vc2PartChords.h (v808).  Checked by VSynthEmuVc2PlayTest.
#include "Vc2PartChords.h"
#include "Vc2ChordSettings.h"
#include "Vc2PatchStore.h"
#include <algorithm>

namespace {
constexpr int kHoldPedal = 64;   // [FW 0x8930a3a0]

// What the chord memory takes, by the message's class: false for one it leaves to the part
struct Taken {
    uint8_t status;   // [FW] MIDI's
    bool (*give)(Vc2ChordMemory& chords, int data1, int data2);
};
constexpr Taken kTaken[] = {
    { 0x80,
      [](Vc2ChordMemory& c, int key, int) {
          c.release(key);
          return true;
      } },
    { 0x90,
      [](Vc2ChordMemory& c, int key, int velocity) {
          c.press(key, velocity);
          return true;
      } },
    { 0xb0,
      [](Vc2ChordMemory& c, int number, int value) {
          if (number == kHoldPedal) c.pedal(value);
          return number == kHoldPedal;
      } },
};
} // namespace

Vc2PartChords::Vc2PartChords() : store_(static_cast<size_t>(kVc2StoreBytes)) {
    chords_.setChannel(0);   // the plugin's part hears channel 1
}

int Vc2PartChords::ask() {
    const Vc2ChordAsked a = vc2ChordAsked(none_ ? empty_ : store_, system_);
    chords_.setSettings(a.settings);
    chords_.setPattern(a.pattern);
    chords_.chords = a.chords;
    return a.patchCategory;
}

bool Vc2PartChords::system(const Vc2System& system) {
    const bool was = chords_.on;
    std::ranges::copy(system.bytes, system_.bytes.begin());
    ask();
    return chords_.on != was;
}

void Vc2PartChords::patch(const std::vector<uint8_t>* store) {
    none_ = store == nullptr;
    if (!none_) std::ranges::copy(*store, store_.begin());
    chords_.stop();
    chords_.patchCategory = ask();
}

void Vc2PartChords::edited(const std::vector<uint8_t>& store) {
    none_ = false;
    std::ranges::copy(store, store_.begin());
    ask();
}

bool Vc2PartChords::take(uint8_t status, uint8_t data1, uint8_t data2) {
    const auto* const t = std::ranges::find(kTaken, status, &Taken::status);
    return chords_.on && data1 < XtArpeggio::kKeys && t != std::end(kTaken) && t->give(chords_, data1, data2);
}

void Vc2PartChords::clock(uint32_t fed) {
    const uint32_t ticks = fed - fed_;
    fed_ = fed;
    if (ticks > 0) chords_.tick(static_cast<int32_t>(ticks));
}
