// The effect chip as the sampler's source (v721; HARDWARE_FIRMWARE.md {#sampler}): the routing rom.2's sampler asks for,
// and the words the chip hands back for it.
#include "Sh4Interp.h"
#include "XtFxChip.h"
#include "XtFxControl.h"
#include <array>

namespace {
constexpr uint32_t kResample = 4;   // [FW 0x894a7464] Input Source RESAMPL's code, the routing's wanted byte 1
constexpr uint32_t kAnalog = 0;     // [FW 0x894a741a] and ANALOG's, whose slots the unit gives the plugin's input
constexpr size_t kRatio = 5;      // Limiter Ratio's place in XtPreEffect
constexpr int8_t kLimiter = 2;    // [FW] PreEffect Type LMT+NS
constexpr uint32_t kValuesAt = 0x8C0F0100;   // the bytes handed over, in the interpreter's memory, clear of the Matrix's
constexpr int kBlockFrames = 32;   // the most a process() takes, the bus's block
constexpr unsigned kWords = 4;      // [FW 0x894db220] the words of a returned frame the sampler is given
// [FW] the returned frame's word k is GRAM 0x90 + 2k ({#input-way-in}), which reads one on once the chip has rotated
constexpr unsigned kFirstBack = 0x91;
}

bool XtFxControl::sample(const std::optional<XtFxSampling>& s) {
    if (!image_.sampleSource) return false;
    if (s == sampling_) return true;
    sampling_ = s;
    dirty_ |= BlockInput;
    return true;
}

// [FW 0x894a7100] The sampler's set-up, its calls in its order: the source (v722: the input as ANALOG), the type, the gain, on.  Its end (0x894a6c10)
// puts bytes 1, 2 and 5 back to 0 as the EXT IN request does, so with no sampling the request alone is the end.
void XtFxControl::requestSampling() {
    if (!sampling_) return;
    call(image_.sampleSource, { sampling_->input ? kAnalog : kResample });
    call(image_.sampleType, { static_cast<uint32_t>(sampling_->type) });
    call(image_.sampleGain, { static_cast<uint32_t>(sampling_->preGain) });
    call(image_.sampleOn, { 1 });
}

// The plugin's own, not the XT's (d-43).  For RESAMPL the event's routine (0x894aea70) fades MAIN out (word 0x34) and
// plays the sound being recorded in its place at 0x7ff, a sixteenth (words 0x16e, 0x172): 24 dB down in the host's mix
// for as long as the sampler is armed.  And its switch (wanted byte 5) sends DIR, the XT's metronome, to MAIN's outs as
// well (words 0x1fa, 0x1fe), which would double a tone on DIR.  The five words go back to what every other source's
// routing gives them, in the same batch, so the chip never plays a frame with the others.  What it hands the sampler
// doesn't pass through them.
void XtFxControl::keepMain() {
    if (!sampling_) return;
    struct Coefficient { uint32_t word, value; };
    static constexpr Coefficient kMainHeard[] = {   // [FW 0x894aeb0c], and the switch's off
        { 0x34, 0x20 }, { 0x16e, 0 }, { 0x172, 0 }, { 0x1fa, 0 }, { 0x1fe, 0 }
    };
    for (const Coefficient& c : kMainHeard) call(image_.putCoefficient, { c.word, c.value, 0 });
}

// [FW 0x894a76ac] The set-up's last calls to the chip: the pre-effect's type and values, then the event that sends them,
// which the effect task runs after the routing's.  OFF too: the driver's start leaves no type applied (0x894d3af0's
// 0x80), so the first sends OFF's two words.
// The plugin's own (d-45): as LMT+NS is chosen the event's routine takes Ratio as sent and sends the rest (0x894d3e02),
// so on the XT the limiter keeps the ratio the chip had until Ratio is moved.  Chosen here with another ratio first,
// the wanted one is a move, and the routine sends it.
void XtFxControl::setPreEffect() {
    if (!sampling_) return;
    const XtPreEffect wanted = sampling_->preEffect;
    const bool chosen = wanted[0] == kLimiter && preEffectSent_ != kLimiter;
    preEffectSent_ = wanted[0];
    if (chosen) {
        XtPreEffect other = wanted;
        other[kRatio] = wanted[kRatio] == 0 ? 1 : 0;
        sendPreEffect(other);
    }
    sendPreEffect(wanted);
}

void XtFxControl::sendPreEffect(const XtPreEffect& p) {
    call(image_.preEffectType, { static_cast<uint32_t>(p[0]) });
    const auto bytes = xtPreEffectBytes(p);
    sh4_->write(kValuesAt, bytes.data(), bytes.size());
    call(image_.preEffectValues, { kValuesAt });
    call(image_.preEffectEvent);
}

// A word's 24 bits at the top of an int32, as frameBack's are
void XtFxUnit::sampledBack(int i) {
    if (i < 0 || i >= kBlockFrames) return;
    const unsigned first = kWords * static_cast<unsigned>(i);
    for (unsigned k = 0; k < kWords; ++k)
        sampled_[first + k] = static_cast<int32_t>(static_cast<uint32_t>(chip_->gram(kFirstBack + 2 * k)) << 8);
}
