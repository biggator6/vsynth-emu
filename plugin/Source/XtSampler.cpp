// The XT's sampler (XtSampler.h, v721; HARDWARE_FIRMWARE.md {#sampler})
#include "XtSampler.h"
#include <algorithm>
#include <iterator>

namespace {
constexpr int kStepFrames = 441;   // [FW 0x894a71e6] 0x1b9: ten milliseconds of 44.1 kHz
constexpr uint8_t kNoteOn = 0x90, kChannelOf = 0x0f, kSystem = 0xf0;      // [FW 0x894a7f7e] a status, less its channel
constexpr uint8_t kSequencerStart = 0xfa, kSequencerStop = 0xfc;          // [FW 0x894a7f3c] [FW 0x894a8066]
constexpr int kSampleShift = 16;   // [FW 0x894a7c0a] a word's top 16 bits are the sample
}

long XtSampler::ringFrames(int preTrigger) {
    return static_cast<long>(preTrigger) * kStepFrames / kFrames * kFrames + kFrames;
}

bool XtSampler::arm(const Setup& s, const Memory& m) {
    setup_ = s;
    memory_ = m;
    ring_ = ringFrames(s.preTrigger);
    ringAt_ = recorded_ = 0;
    capacity_ = m.takeSamples / channels();
    const bool fits = m.take && m.ring && capacity_ > ring_;   // [FW 0x894a7340]
    state_ = fits ? State::ready : State::none;
    return fits;
}

bool XtSampler::start() {
    switch (state_) {
        case State::ready:
            if (setup_.trigger != Trigger::manual) state_ = State::waiting;
            else state_ = setup_.countIn > 0 ? State::countIn : State::recording;
            return true;
        case State::waiting:
        case State::countIn:
            state_ = State::recording;
            return true;
        case State::recording:
        case State::stopped:
        case State::none: break;
    }
    return false;
}

void XtSampler::stop() { state_ = State::stopped; }

void XtSampler::message(uint8_t status) {
    const uint8_t kind = status < kSystem ? status & static_cast<uint8_t>(~kChannelOf) : status;
    if (state_ == State::waiting) {
        const bool note = setup_.trigger == Trigger::note && kind == kNoteOn;
        const bool sequencer = setup_.trigger == Trigger::midi && kind == kSequencerStart;
        if (note || sequencer) start();
    } else if (state_ == State::recording && setup_.trigger == Trigger::midi && kind == kSequencerStop) {
        stop();
    }
}

void XtSampler::clearPeaks() { std::fill(std::begin(peak_), std::end(peak_), 0); }

// [FW 0x894a7920] A peak is the word's size; the most negative word's is itself, negative, so it never counts
void XtSampler::meter(int word, int32_t v) {
    const int32_t size = v < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(v)) : v;
    peak_[word] = std::max(peak_[word], size);
}

void XtSampler::block(const int32_t* words) {
    if (state_ > State::recording) {   // [FW 0x894a7c30] not sampling: the meters of words 2 and 3 alone
        for (int i = 0; i < kFrames; ++i)
            for (int w = 2; w < kWords; ++w) meter(w, words[kWords * i + w]);
        return;
    }
    take(words);
    put();
}

void XtSampler::take(const int32_t* words) {
    const int ch = channels();
    for (int i = 0; i < kFrames; ++i) {
        const int32_t* f = words + kWords * i;
        for (int c = 0; c < ch; ++c) block_[ch * i + c] = f[c];
        if (ch == 2) {
            for (int w = 0; w < kWords; ++w) meter(w, f[w]);
            continue;
        }
        const int32_t before = peak_[0];
        meter(0, f[0]);
        if (peak_[0] != before) peak_[1] = peak_[0];   // [FW 0x894a7a4e] a mono type's one level on both meters
        meter(2, f[2]);
        meter(3, f[3]);
    }
    const bool loud = setup_.threshold <= peak_[0] || setup_.threshold <= peak_[1];
    if (setup_.trigger == Trigger::level && state_ == State::waiting && loud) start();   // this block recorded already
}

void XtSampler::put() {
    const int ch = channels();
    int16_t* to = nullptr;
    if (state_ == State::recording) {
        if (capacity_ - ring_ < recorded_ + kSpare) {
            stop();
            return;
        }
        to = memory_.take + ch * (ring_ + recorded_);
        recorded_ += kFrames;
    } else {
        if (ring_ < ringAt_ + kFrames) ringAt_ = 0;
        to = memory_.ring + ch * ringAt_;
        ringAt_ += kFrames;
    }
    for (int i = 0; i < ch * kFrames; ++i) to[i] = static_cast<int16_t>(block_[i] >> kSampleShift);
}

void XtSampler::finish() {
    if (state_ != State::stopped) return;
    const int ch = channels();
    int16_t* out = std::copy(memory_.ring + ch * ringAt_, memory_.ring + ch * ring_, memory_.take);
    std::copy(memory_.ring, memory_.ring + ch * ringAt_, out);
}
