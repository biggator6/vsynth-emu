#pragma once
// The sampler between the plugin's message thread and XtSynth's audio (v721; XtSampler.h, HARDWARE_FIRMWARE.md
// {#sampler}): a take, its memory made and freed on the message thread, given to the audio thread to record into and
// play back, and what it has done read back.  The audio thread holds one take at a time and says which it may still
// touch, so a take let go of is freed only once it can't be read.  Nothing on the audio thread locks or allocates.
#include "XtBus.h"
#include "XtMetronome.h"
#include "XtPreview.h"
#include "XtSampler.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

// One recording: its memory, the recorder writing it, and what the two threads say of it
struct XtTake {
    enum class Ask : uint8_t { none, start, stop, play, quiet };
    static constexpr int kMeters = 2;                    // the sound's two words
    struct Click {                                       // v723: its metronome's settings and sound
        XtMetronome::Setup setup;
        std::shared_ptr<const XtMetronomeSound> sound;
    };
    // `outside` (v722): the plugin's input its source, not MAIN.  Its memory zeroed here, so the
    // audio thread meets no new page
    XtTake(const XtSampler::Setup& s, long mostFrames, bool outside, const Click& click);

    const XtSampler::Setup setup;
    const bool input;
    std::vector<int16_t> samples, ring;
    XtSampler recorder;                                  // the audio thread's until `state` says stopped
    XtMetronome metronome;                               // and so is this
    std::atomic<Ask> ask { Ask::none };
    std::atomic<XtSampler::State> state { XtSampler::State::none };
    std::atomic<long> recorded { 0 };
    std::array<std::atomic<int32_t>, kMeters> peaks {};  // the most since the meter was last read
    std::atomic<bool> playing { false };
    std::array<float, kMeters> dc {};                    // the audio thread's: each word's DC, without the chip
    bool whole = false;                                  // the message thread's: the ring put before the rest

    bool stopped() const { return state.load(std::memory_order_acquire) == XtSampler::State::stopped; }
};

class XtSampling {
public:
    // ── The message thread ──
    // A new take of `mostFrames`, its Pre Trigger's among them, of MAIN or the plugin's `input`, given to the audio in
    // place of any other; false where it has no room for its Pre Trigger
    bool arm(const XtSampler::Setup& s, long mostFrames, bool input, const XtTake::Click& click);
    void start() { ask(XtTake::Ask::start); }
    void stop() { ask(XtTake::Ask::stop); }
    // The take played from its start, once it has stopped; its end stops it, or this
    void play(bool on) { ask(on ? XtTake::Ask::play : XtTake::Ask::quiet); }
    void letGo();                       // no take: its memory freed once the audio has let go of it too
    // The take, none before one is armed.  Once it has stopped, whole: its Pre Trigger's frames at its start
    const XtTake* take();
    // The most the sound's word `side` has reached since the last read, of the word's full scale
    float meter(int side);

    // ── The audio thread, at each block's output ──
    // The take given picked up, and what's asked of it done: before the preview player's block, which plays it
    void before(XtPreview& player);
    void playerTaken() { plays_ = false; }   // the player started on something else
    bool playing() const { return plays_; }   // the player on the take
    bool listening() const { return held_ != nullptr && held_->recorder.state() < XtSampler::State::stopped; }
    // A MIDI message by its status, as it reaches the synth (v722): the take's trigger, or its stop
    void message(uint8_t status);
    // The tempo clock's ticks of each millisecond (v723), on which the take's metronome clicks and counts it in
    void tick(int32_t ticks);
    // The block's click added to the outs (L, R a frame), once the recorder has had the block: heard, never recorded.
    // None once the take is made, or while the host renders to a file (d-36)
    void click(float* lr);
    void setRendering(bool r) { rendering_ = r; }
    // The block's words as the effect chip hands them back (XtFxUnit::sampled)
    void block(const int32_t* words);
    // Without the chip (Effects off): the block's MAIN, 8 floats a frame in the bus's units, and `added` (int32 L then R)
    // or none, or the block of the plugin's input (`outside`, int32 L then R, or none: silence) where that is the take's
    // source, made into those words by the chip's law: Sampling Type, and Pre Gain as `gain` says
    void withoutChip(const float* frame, const int32_t* added, const int32_t* outside);
    // A chip of the sampler's own (v724), routed for it, which the block goes through there instead, or none: what the
    // pre-effects need with Effects off.  Any thread; it outlives the audio
    void setChip(XtBusSink* own) { own_.store(own, std::memory_order_release); }
    void setGain(float times) { gain_.store(times, std::memory_order_relaxed); }   // any thread
    void setClickLevel(int level) { clickLevel_.store(level, std::memory_order_relaxed); }   // any thread

private:
    void ask(XtTake::Ask a);
    void sweep();
    void show();
    void throughOwn(XtBusSink& own, const float* frame, const int32_t* added, const int32_t* outside);
    template <class Act>
    void moved(Act&& act);              // the held take's recorder moved by `act`, its metronome following
    std::vector<std::unique_ptr<XtTake>> takes_;   // the message thread's: the one given, last, and those not yet let go
    std::atomic<XtTake*> given_ { nullptr };       // what the audio is to hold
    std::atomic<XtTake*> touched_ { nullptr };     // what it may be reading
    XtTake* held_ = nullptr;                       // the audio thread's
    bool plays_ = false;                           // the preview player is on the held take
    bool rendering_ = false;                       // the audio thread's (v723)
    std::atomic<XtBusSink*> own_ { nullptr };
    std::atomic<float> gain_ { 1.0f };
    std::atomic<int> clickLevel_ { 0 };
};
