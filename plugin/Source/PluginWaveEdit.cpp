// A loaded wave's edits from the WAVE page, as XtSynth plays them (PluginWaveEdit.h, v479)
#include "PluginWaveEdit.h"
#include "PluginControlReads.h"
#include "PluginParamIds.h"
#include "PluginPlayedWave.h"
#include "PluginProcessor.h"
#include "XtPatch.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr float kPercent = 100.0f;
constexpr int kNearest = 256;   // floats tried each way from the plain share: enough for any wave of 2^24 frames
const juce::String kBackward = "bwd", kCut = "cut", kEvents = "ev", kFine = "fine";
const std::array<juce::Identifier, 2> kStateKeys { "waveEdit", "waveEdit2" };   // OSC 1's, OSC 2's

// A value as the host's parameter holds it once set, and as the state's raw value reads it back (JUCE keeps the
// denormalised value and hands out its normalised copy denormalised again)
float held(const juce::RangedAudioParameter& p, float v) {
    const float kept = p.convertFrom0to1(p.convertTo0to1(v));
    return p.convertFrom0to1(p.convertTo0to1(kept));
}
}

int waveLoopFrame(float percent, long frames) { return waveLoopFrameOfShare(percent / kPercent, frames); }

int waveLoopFrameOfShare(float share, long frames) {
    const long last = frames - 1;
    return (int)std::lround((double)std::clamp(share, 0.0f, 1.0f) * (double)last);
}

float waveLoopPercentFor(const juce::RangedAudioParameter& p, int frame, long frames) {
    const long last = frames - 1;
    if (last <= 0) return 0.0f;
    const float plain = (float)(kPercent * (double)frame / (double)last);
    float up = plain, down = plain, best = plain;
    long off = std::abs((long)waveLoopFrame(held(p, plain), frames) - frame);
    for (int k = 0; k < kNearest && off > 0; ++k) {   // the nearest frame it can give, where it can't give this one
        for (const float c : { up, down })
            if (const long d = std::abs((long)waveLoopFrame(held(p, c), frames) - frame); d < off) {
                off = d;
                best = c;
            }
        up = std::nextafter(up, kPercent + 1.0f);
        down = std::nextafter(down, -1.0f);
    }
    return best;
}

void waveEditOnto(const PluginWaveEdit& edit, const XtWaveFile& own, XtEncoded& e) {
    if (edit.backward) xtWaveBackwardOnto(edit.bwdMode, edit.bwdStart, edit.bwdEnd, e.frames, e);
    if (!edit.fine) return;
    e.headerCents = *edit.fine;
    e.tune = xtWaveTune(e.headerCents, own.tuneFine, own.tune);
}

juce::String waveEditText(const PluginWaveEdit& edit) {
    juce::StringArray words;
    if (edit.backward)
        words.add(kBackward + "=" + juce::String(edit.bwdMode) + "," + juce::String(edit.bwdStart) + "," +
                  juce::String(edit.bwdEnd));
    if (edit.cut) words.add(kCut + "=" + juce::String(edit.keepFrom) + "," + juce::String(edit.keepTo));
    if (!edit.events.empty()) {   // "ev=depth:+frame,-frame,…", an add or a delete each, in order
        juce::StringArray each;
        for (const XtFwEventEdit& e : edit.events) each.add((e.add ? "+" : "-") + juce::String(e.at));
        words.add(kEvents + "=" + juce::String(edit.eventsDepth) + ":" + each.joinIntoString(","));
    }
    if (edit.fine) words.add(kFine + "=" + juce::String(*edit.fine));
    return words.joinIntoString(";");
}

PluginWaveEdit PluginWaveEdits::backward(const VSynthEmuProcessor& p, int osc) {
    const juce::ScopedLock lock(p.bufferLock_);
    return waveBackwardOf(p.wave_[osc].encoded.get());
}

PluginWaveEdit PluginWaveEdits::edit(const VSynthEmuProcessor& p, int osc) {
    const juce::ScopedLock lock(p.bufferLock_);
    return p.wave_[osc].edit;
}

PluginPlayedWave PluginWaveEdits::played(const VSynthEmuProcessor& p, int osc, long frames) {
    PluginPlayedWave w;
    w.file = fileOf(p, osc);
    w.frames = frames;
    w.depth = juce::roundToInt(p.raw(Params::oscId(osc, Params::kEncodeDepth)));
    w.loopStart = p.raw(Params::oscId(osc, Params::kLoopStart)) / kPercent;   // as xtControls reads them
    w.loopEnd = p.raw(Params::oscId(osc, Params::kLoopEnd)) / kPercent;
    w.originalKey = juce::roundToInt(p.raw(Params::oscId(osc, Params::kRootKey)));   // v730, as xtControls reads them
    w.tempo = ControlReads::tenThousands(p.raw(Params::oscId(osc, Params::kOrigTempo)));
    w.loopMode = juce::roundToInt(p.raw(Params::oscId(osc, Params::kLoopMode)));
    const juce::ScopedLock lock(p.bufferLock_);
    const auto& kept = p.wave_[osc];
    w.edit = kept.edit;
    w.encoded = kept.encoded;
    w.ownType = kept.ownType;
    w.audio = kept.buffer;
    w.rate = kept.rate;
    w.bits = kept.bits;
    return w;
}

void PluginWaveEdits::setBackward(VSynthEmuProcessor& p, int osc, const PluginWaveEdit& edit) {
    {
        const juce::ScopedLock lock(p.bufferLock_);
        PluginWaveEdit& kept = p.wave_[osc].edit;   // the backward loop's from `edit`, the cut as it was
        if (edit.backward) waveEditBackward(kept, edit.bwdMode, edit.bwdStart, edit.bwdEnd);
        else kept.backward = false;
    }
    p.reencode(osc);
}

int PluginWaveEdits::fine(const VSynthEmuProcessor& p, int osc) {
    const juce::ScopedLock lock(p.bufferLock_);
    const auto& wave = p.wave_[osc];
    if (wave.edit.fine) return *wave.edit.fine;   // the session's at once, its encode still to come
    return wave.encoded ? wave.encoded->headerCents : 0;
}

void PluginWaveEdits::setFine(VSynthEmuProcessor& p, int osc, int cents) {
    {
        const juce::ScopedLock lock(p.bufferLock_);
        p.wave_[osc].edit.fine = cents;
    }
    p.reencode(osc);
}

void PluginWaveEdits::forget(VSynthEmuProcessor& p, int osc) {
    const juce::ScopedLock lock(p.bufferLock_);
    p.wave_[osc].edit = {};
}

void PluginWaveEdits::toState(const VSynthEmuProcessor& p, juce::ValueTree& state) {
    for (int osc = 0; osc < 2; ++osc) state.setProperty(kStateKeys[(size_t)osc], waveEditText(edit(p, osc)), nullptr);
}

void PluginWaveEdits::fromState(VSynthEmuProcessor& p, const juce::ValueTree& state) {
    const juce::ScopedLock lock(p.bufferLock_);
    for (int osc = 0; osc < 2; ++osc)
        p.wave_[osc].edit = waveEditFromText(state.getProperty(kStateKeys[(size_t)osc]).toString());
}

PluginWaveEdit waveEditFromText(const juce::String& text) {
    PluginWaveEdit edit;
    for (const auto& word : juce::StringArray::fromTokens(text, ";", "")) {
        const juce::String key = word.upToFirstOccurrenceOf("=", false, false);
        const auto v = juce::StringArray::fromTokens(word.fromFirstOccurrenceOf("=", false, false), ",", "");
        if (key == kFine && v.size() == 1) edit.fine = v[0].getIntValue();   // v730
        if (key == kBackward && v.size() == 3) {
            waveEditBackward(edit, v[0].getIntValue(), v[1].getIntValue(), v[2].getIntValue());
        } else if (key == kCut && v.size() == 2) {
            waveEditCut(edit, (long)v[0].getLargeIntValue(), (long)v[1].getLargeIntValue());
        } else if (key == kEvents) {
            const juce::String said = word.fromFirstOccurrenceOf("=", false, false);
            edit.eventsDepth = said.upToFirstOccurrenceOf(":", false, false).getIntValue();
            for (const auto& e : juce::StringArray::fromTokens(said.fromFirstOccurrenceOf(":", false, false), ",", ""))
                edit.events.push_back({ e.startsWithChar('+'), (uint32_t)e.substring(1).getLargeIntValue() });
        }
    }
    return edit;
}
