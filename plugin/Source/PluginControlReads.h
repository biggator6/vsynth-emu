#pragma once
// The parameters the audio thread reads, each looked up by its ID once (v664).  Until then every block looked up every
// parameter xtControls reads by its string, and built some of those strings first: over a thousand allocations a block.
#include "PluginMidiEdits.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>
#include <concepts>
#include <vector>

// The parameters processBlock's own parts read each block (moved from PluginProcessor.h; Effects and the Time Trip
// knob with them, v664).  A mode without one has none: null, and never read there.
struct BlockReads {
    explicit BlockReads(const juce::AudioProcessorValueTreeState& s);
    const std::atomic<float>* oscType;
    const std::atomic<float>* osc2Switch;
    const std::atomic<float>* extInType;
    const std::atomic<float>* fxOn;
    const std::atomic<float>* tripPad;
};

// xtControls' reads.  The readers take the same parameters in the same order every time, whatever the values, so the
// parameters' raw values are found once, in that order (a run by name, kept), and every run after takes the next of
// the list.  A reader names each parameter; a name that has to be built is given as a function, which only a run by
// name calls, so a run by the list builds no string.
namespace ControlReads {
using Raw = const std::atomic<float>*;

// A parameter's value to its control's, as the readers have always made each (xtControls' knob and kf, v190, and the
// rest written where they were used): rounded; a keyfollow's, to its step of 10, and that as a patch stores it; cut to
// a whole number; BPM × 10000; a switch's, on from a half or only past it; whether a choice is its first; a hundredth.
inline int knob(float v) { return (int)std::lround(v); }
inline int kf(float v) { return 10 * (int)std::lround(v / 10.0f); }
inline int kfTenth(float v) { return kf(v) / 10; }
inline int cut(float v) { return (int)v; }
inline int tenThousands(float v) { return (int)std::lround(v * 10000.0f); }
inline bool atHalf(float v) { return v >= 0.5f; }
inline bool overHalf(float v) { return v > 0.5f; }
inline bool zeroKnob(float v) { return knob(v) == 0; }
inline bool anyKnob(float v) { return knob(v) != 0; }
inline float hundredth(float v) { return v / 100.0f; }
// Snapped to a parameter's step: the ranges' float conversions leave the defaults at e.g. 0.99999994, and the
// firmware's fixed-point steps would play that, not 1 (a centred XT knob is exact).  To the cent, and BPM × 10
inline float snapped(float v, float step) { return std::round(v / step) * step; }
inline float toCent(float v) { return snapped(v, 0.01f); }
inline int tenths(float v) { return (int)std::lround(snapped(v, 0.1f) * 10.0f); }

// A row of a reader's table: a parameter's name, the field of the record R it is read into, and how its value becomes
// the field's (a whole number rounded, unless the row says otherwise).  The name is the parameter's ID, or the part of
// it the reader's `named` makes the ID from.
template <class R> class Field {
public:
    Field(const juce::String& n, int R::* field, int (*as)(float) = knob)
        : name(n), whole_(field), toWhole_(as), put_(&Field::putWhole) {}
    Field(const juce::String& n, bool R::* field, bool (*as)(float))
        : name(n), flag_(field), toFlag_(as), put_(&Field::putFlag) {}
    Field(const juce::String& n, float R::* field, float (*as)(float))
        : name(n), real_(field), toReal_(as), put_(&Field::putReal) {}
    void put(R& record, float v) const { (this->*put_)(record, v); }
    juce::String name;

private:
    void putWhole(R& record, float v) const { record.*whole_ = toWhole_(v); }
    void putFlag(R& record, float v) const { record.*flag_ = toFlag_(v); }
    void putReal(R& record, float v) const { record.*real_ = toReal_(v); }
    int R::* whole_ = nullptr;
    int (*toWhole_)(float) = nullptr;
    bool R::* flag_ = nullptr;
    bool (*toFlag_)(float) = nullptr;
    float R::* real_ = nullptr;
    float (*toReal_)(float) = nullptr;
    void (Field::*put_)(R&, float) const;
};

// A row's name as its parameter's ID, for a table whose names are the IDs
inline juce::String asNamed(const juce::String& id) { return id; }

// One run of the readers, on any thread: by the list, or by each ID's own lookup
class Run {
public:
    // By the list `bound`, which a run by name kept
    Run(const std::vector<Raw>& bound, const PluginMidiEdits& edits) : bound_(&bound), edits_(edits) {}
    // By name; each parameter's raw value kept in `found`, if given, in the order read
    Run(const juce::AudioProcessorValueTreeState& state, const PluginMidiEdits& edits, std::vector<Raw>* found)
        : state_(&state), found_(found), edits_(edits) {}

    // A parameter's value as the synth reads it (a MIDI edit's while the message thread hasn't handed it on, v462);
    // rounded; a keyfollow's.  `id` the ID, or a function that makes it
    template <class Id> float raw(const Id& id) { return edits_.read(next(id)); }
    template <class Id> int knob(const Id& id) { return ControlReads::knob(raw(id)); }
    template <class Id> int kf(const Id& id) { return ControlReads::kf(raw(id)); }

    // Every row of `fields` into `record`; `named` makes a row's ID from its name
    template <class R, class Fields, class Named> void takeAll(R& record, const Fields& fields, const Named& named) {
        for (const Field<R>& f : fields) f.put(record, raw([&] { return named(f.name); }));
    }

    // Whether a run by the list took every one of it, and no more: the readers' order is the list's
    bool tookAll() const { return bound_ != nullptr && at_ == bound_->size(); }

private:
    template <class Id> Raw next(const Id& id) {
        if (bound_ != nullptr) return at_ < bound_->size() ? (*bound_)[at_++] : past();
        const Raw found = state_->getRawParameterValue(named(id));
        if (found_ != nullptr) found_->push_back(found);
        return found;
    }
    Raw past();   // a read past the list's end: counted, and a zero's value
    static const juce::String& named(const juce::String& id) { return id; }
    static juce::String named(const char* id) { return id; }
    template <std::invocable Id> static juce::String named(const Id& id) { return id(); }

    const std::vector<Raw>* bound_ = nullptr;
    const juce::AudioProcessorValueTreeState* state_ = nullptr;
    std::vector<Raw>* found_ = nullptr;
    const PluginMidiEdits& edits_;
    size_t at_ = 0;
};
}  // namespace ControlReads
