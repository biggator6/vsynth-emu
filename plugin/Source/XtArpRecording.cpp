// The arpeggio's recorders between the page and the audio (XtArpRecording.h, v741)
#include "XtArpRecording.h"

namespace {
constexpr int kBankMsb = 0, kBankLsb = 32;     // [FW 0x8930aff0]
constexpr int kModeMessages = 120;             // [MIDI] from All Sound Off on
}

void XtArpRecording::ask(Mode m, const std::shared_ptr<const XtMetronomeSound>& sound) {
    if (!sound_) sound_ = sound;
    asked_.store(static_cast<int>(m), std::memory_order_release);
}

void XtArpRecording::put(const XtArpPattern& p) {
    put_.store(p);
    puts_.fetch_add(1, std::memory_order_release);
}

XtArpRecording::Mode XtArpRecording::mode() const {
    const int asked = asked_.load(std::memory_order_acquire);
    return asked == kNothing ? mode_.load(std::memory_order_acquire) : static_cast<Mode>(asked);
}

bool XtArpRecording::read(XtArpPattern& p) const {
    if (taken_.load(std::memory_order_acquire) != puts_.load(std::memory_order_acquire)) return false;
    p = recorded_.load();
    return true;
}

void XtArpRecording::begin(Mode m, const XtArpPattern& p, const XtArpSettings& s) {
    keys_ = {};
    tookPut_ = puts_.load(std::memory_order_acquire);   // `p` has whatever was put in before
    moves_.store(0, std::memory_order_relaxed);
    given_ = s;
    if (sound_) recorder_.metronome().hold(sound_);
    recorder_.start(m, p, s);
}

// A recording's settings, pattern and cursor as the page has moved them
void XtArpRecording::follow(const XtArpSettings& s) {
    if (!(s == given_)) recorder_.setSettings(s);
    given_ = s;
    const uint32_t put = puts_.load(std::memory_order_acquire);
    if (put != tookPut_) recorder_.put(put_.load());
    tookPut_ = put;
    int by = moves_.exchange(0, std::memory_order_relaxed);
    for (; by > 0; --by) recorder_.forward();
    for (; by < 0; ++by) recorder_.back();
}

bool XtArpRecording::take(const XtArpPattern& p, const XtArpSettings& s) {
    int asked = asked_.load(std::memory_order_acquire);
    const Mode now = recorder_.mode();
    const Mode wanted = asked == kNothing ? now : static_cast<Mode>(asked);
    const bool moved = wanted != now;
    if (moved) {
        recorder_.stop();
        if (wanted != Mode::off) begin(wanted, p, s);
    }
    if (on()) follow(s);
    if (on() || moved) show();
    // Done with only once its mode is shown, so the page never sees neither
    if (asked != kNothing) asked_.compare_exchange_strong(asked, kNothing, std::memory_order_acq_rel);
    return moved;
}

void XtArpRecording::noteOn(int note, int velocity) {
    if (xtArpBit(keys_.data(), note)) return;
    xtArpSetBit(keys_.data(), note);
    recorder_.noteOn(note, velocity);
}

void XtArpRecording::noteOff(int note) {
    if (!xtArpBit(keys_.data(), note)) return;
    xtArpClearBit(keys_.data(), note);
    recorder_.noteOff(note);
}

void XtArpRecording::controller(int number, int value) {
    if (number == kBankMsb || number == kBankLsb || number >= kModeMessages) return;
    recorder_.controller(number, value);
}

void XtArpRecording::tick(int32_t ticks) {
    recorder_.tick(ticks);
    if (on()) show();
}

void XtArpRecording::panic() {
    if (!on()) return;
    recorder_.stop();
    recorder_.player().clearEvents();
    show();
}

void XtArpRecording::show() {
    if (recorder_.changes() != shown_) recorded_.store(recorder_.pattern());
    shown_ = recorder_.changes();
    step_.store(recorder_.step(), std::memory_order_relaxed);
    taken_.store(tookPut_, std::memory_order_release);
    changes_.store(shown_, std::memory_order_release);
    mode_.store(recorder_.mode(), std::memory_order_release);   // last: off, the pattern is whole
}
