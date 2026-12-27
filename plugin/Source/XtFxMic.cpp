// The mic's pre-effect on rom.4's chip (v805; HARDWARE_FIRMWARE.md {#vc2-mic-driver}): rom.4's own driver run on what one
// of its mic settings asks, as its set-up (0x8935a450) runs it.
#include "XtFxMic.h"
#include "Sh4Interp.h"
#include "Vc2MicSetting.h"
#include "XtFxControl.h"

namespace {
constexpr uint32_t kMicBytesAt = 0x8C0F0200;   // the bytes handed over, in the interpreter's memory, clear of the Matrix's

// [FW 0x8935a84e to 0x8935a914] The driver's twenty bytes by their parameters, in its order: the compressor's Attack
// before its Sustain, the limiter's Threshold, Release, Ratio, Attack, Level, the suppressor's two and the level that is
// its type's own, the EQ's seven, and the level of OFF
constexpr std::array<int, XtFxMic::kBytes> kMicBytes {
    0x507, 0x506, 0x508, 0x509, 0x50b, 0x50d, 0x50a, 0x50c, 0x50e, 0x50f,
    0x510, 0x51f, 0x511, 0x512, 0x513, 0x514, 0x515, 0x516, 0x517, 0x51e
};
} // namespace

XtFxMic vc2MicAsked(const Vc2MicSetting& s) {
    XtFxMic m { s.at(kVc2MicGain), s.at(kVc2MicType), {} };
    for (size_t i = 0; i < m.bytes.size(); ++i) m.bytes[i] = static_cast<uint8_t>(s.at(kMicBytes[i]));
    return m;
}

void XtFxControl::mic(const XtFxMic& m) {
    if (!image_.preEffectType || image_.sampleSource || mic_ == m) return;   // rom.2's is its sampler's
    mic_ = m;
    dirty_ |= BlockInput;
}

// [FW 0x8935a68a] The set-up's Pre Gain, into the routing's wanted byte 2, before the event that sends the routing
void XtFxControl::requestMic() {
    if (mic_) call(image_.sampleGain, { static_cast<uint32_t>(mic_->gain) });
}

// [FW 0x8935a844] Its last calls to the chip's side: the type, the twenty bytes, then the event that sends what changed,
// which the effect task runs after the routing's.  The driver's start leaves no type applied, so the first sends it all.
void XtFxControl::sendMic() {
    if (!mic_) return;
    call(image_.preEffectType, { static_cast<uint32_t>(mic_->type) });
    sh4_->write(kMicBytesAt, mic_->bytes.data(), mic_->bytes.size());
    call(image_.preEffectValues, { kMicBytesAt });
    call(image_.preEffectEvent);
}
