// The XT's metronome (XtMetronome.h, v723; HARDWARE_FIRMWARE.md {#sampler-metronome})
#include "XtMetronome.h"
#include "XtFloat.h"
#include <algorithm>
#include <array>
#include <utility>

namespace {
constexpr int32_t kWholeTicks = 1920;                           // [FW 0x894db016] a whole note's
constexpr int kSampleScale = 1 << 12;                           // [FW 0x894dac78]
constexpr std::array<int32_t, 5> kUnits { 2, 4, 8, 16, 32 };    // [FW 0x894da920]

// What each Metro Type does, in Type's order: heard at all, and from the set-up to the end, not from START to STOP
struct Way { bool heard, throughout; };
constexpr std::array<Way, 3> kWays { { { false, false }, { true, false }, { true, true } } };

const Way& wayOf(XtMetronome::Type t) { return kWays[static_cast<size_t>(t)]; }
}

void XtMetronome::setUp(const Setup& s, int measures, std::shared_ptr<const XtMetronomeSound> sound) {
    *this = {};
    setup_ = s;
    sound_ = std::move(sound);
    mixed_ = wayOf(s.type).heard;
    measures_ = mixed_ ? measures : 0;   // [FW 0x894a7864] none with the metronome OFF
    if (wayOf(s.type).throughout) start();
}

void XtMetronome::follow(XtSampler::State was, XtSampler::State is) {
    if (was == is) return;
    const bool throughout = wayOf(setup_.type).throughout;
    if (is == XtSampler::State::stopped) {
        mixed_ = mixed_ && throughout;   // [FW 0x894a6bee]
        return;
    }
    // [FW 0x894a6a2c] a START that waits for a trigger is silent, and one that ends the count changes no click
    if (is == XtSampler::State::waiting || was == XtSampler::State::countIn) return;
    if (is == XtSampler::State::countIn) left_ = measures_ + 1;
    if (mixed_) start();
}

// Its firmware has one for REC, which leaves the beat, and one for ALWAYS (0x894da850), which leaves it on: at REC's the
// beat is the first already
void XtMetronome::start() {
    on_ = true;
    beat_ = 0;
    next_ = now_;
}

bool XtMetronome::tick(int32_t ticks) {
    now_ += ticks;
    return on_ && next_ <= now_ && click();
}

void XtMetronome::sound(bool accented) {
    accented_ = accented;
    place_ = 0;
    frames_ = accented ? XtMetronomeSound::kAccentFrames : XtMetronomeSound::kBeatFrames;
}

void XtMetronome::open() {
    on_ = false;
    mixed_ = true;
}

void XtMetronome::beat(bool accented) {
    sound(accented);
    on_ = true;
}

bool XtMetronome::click() {
    sound(beat_ == 0);
    const bool last = accented_ && left_ > 0 && --left_ == 0;
    if (++beat_ >= setup_.beats) beat_ = 0;
    next_ += kWholeTicks / kUnits[setup_.unit];
    return last;
}

void XtMetronome::addTo(float* lr, int level) {
    constexpr float kWordToOut = 0x1p-30f;
    std::array<int32_t, kFrames> words {};
    if (!block(words.data(), level)) return;
    for (const int32_t w : words)
        for (int side = 0; side < 2; ++side) *lr++ += static_cast<float>(w) * kWordToOut;
}

bool XtMetronome::block(int32_t* out, int level) {
    if (!mixed_ || !on_ || !sound_ || place_ >= frames_) return false;
    const int16_t* from = (accented_ ? sound_->accent : sound_->beat).data() + place_;
    const float gain = sound_->gains[static_cast<size_t>(std::clamp(level, 0, XtMetronomeSound::kLevels - 1))];
    for (int i = 0; i < kFrames; ++i)
        out[i] = static_cast<int32_t>(xtf::mul(xtf::flt(from[i] * kSampleScale), gain));
    place_ += kFrames;
    return true;
}
