// A loaded wave's events edited on the WAVE page, the XT's own Encode screen's adds and deletes (PluginWaveEdit.h,
// v481; HARDWARE_FIRMWARE.md {#wave-edit-read}): kept in the session in order at the Encode Depth they were made at, run
// by the XT's own routines in the wave's encode (XtFwEvents.h), each one the XT refuses dropped and said; v657, what
// came of each new one said, taken or not
#include "PluginParamIds.h"
#include "PluginProcessor.h"
#include "PluginStartOffset.h"
#include "PluginWaveEdit.h"

#include <algorithm>
#include <iterator>
#include <set>

namespace {
constexpr int kSixteenths = 16;   // a vpdt's positions are in 1/16 sample
constexpr int kTypeLite = 0;      // XtEncoded::type's LITE, which has no events (v657)

// The events an encoded wave plays, in frames, in order; none for none
std::vector<long> framesOf(const std::shared_ptr<const XtEncoded>& e) {
    std::vector<long> frames;
    if (!e) return frames;
    for (const int32_t at : xtVpdtEvents(e->vpdt, e->type, e->channels)) frames.push_back(at / kSixteenths);
    return frames;
}
} // namespace

bool waveEventsStand(const PluginWaveEdit& edit, int depth) {
    return !edit.events.empty() && edit.eventsDepth == depth;
}

void waveEventsDrop(PluginWaveEdit& edit) {
    edit.events.clear();
    edit.eventsDepth = -1;
    edit.eventsJudged = 0;
}

juce::String waveEventsSaid(const std::vector<XtFwEventEdit>& edits, const std::vector<int>& results, size_t judged) {
    juce::String refused;   // the XT's message for the first it refused, old or new
    int taken = 0;          // the new ones it took
    for (size_t i = 0; i < results.size(); ++i) {
        if (results[i] != kEventDone && refused.isEmpty()) refused = xtFwEventMessage(results[i]);
        if (results[i] == kEventDone && i >= judged) ++taken;
    }
    if (refused.isNotEmpty()) return taken > 0 ? juce::String(taken) + " taken; " + refused : refused;
    if (taken > 1) return juce::String(taken) + " event edits taken";
    if (taken < 1 || edits.empty()) return {};
    const XtFwEventEdit& e = edits.back();   // the one new edit, the last made
    return juce::String(e.add ? "Event added at " : "Event deleted at ") + startOffsetText((int)e.at);
}

void PluginWaveEdits::editEvent(VSynthEmuProcessor& p, int osc, const XtFwEventEdit& edit) {
    const int depth = juce::roundToInt(p.raw(Params::oscId(osc, Params::kEncodeDepth)));   // as the synth reads it (v462)
    {
        const juce::ScopedLock lock(p.bufferLock_);
        PluginWaveEdit& e = p.wave_[osc].edit;
        if (e.eventsDepth != depth) waveEventsDrop(e);   // made at another depth: the XT's are gone with it
        e.eventsDepth = depth;
        e.events.push_back(edit);
    }
    p.reencode(osc);
}

std::shared_ptr<const XtEncoded> PluginWaveEdits::encoded(const VSynthEmuProcessor& p, int osc) {
    const juce::ScopedLock lock(p.bufferLock_);
    return p.wave_[osc].encoded;
}

std::vector<long> PluginWaveEdits::events(const VSynthEmuProcessor& p, int osc) {
    return framesOf(encoded(p, osc));
}

void PluginWaveEdits::learnSpan(VSynthEmuProcessor& p, int osc) {
    const std::shared_ptr<const XtEncoded> e = p.hasFileLoaded(osc) ? encoded(p, osc) : nullptr;
    p.midiIn().spans.setWave(osc, e ? (long)e->frames : 0, (long)framesOf(e).size());
}

// The wave and its edits read together: the encode sets the one and the XT's word on the other under the lock (v655)
PluginEventsShown PluginWaveEdits::shown(const VSynthEmuProcessor& p, int osc) {
    std::shared_ptr<const XtEncoded> e;
    std::vector<XtFwEventEdit> edits;
    {
        const juce::ScopedLock lock(p.bufferLock_);
        e = p.wave_[osc].encoded;
        edits = p.wave_[osc].edit.events;
    }
    PluginEventsShown s;
    s.played = framesOf(e);
    s.lite = e && e->type == kTypeLite;   // v657: why the page's event buttons are grey
    for (int i = 0; e && !s.lite && i < e->vpnoCount && i < (int)e->vpno.size(); ++i)   // v690: STEP's and EVENT's steps
        if (e->vpno[(size_t)i] < s.played.size()) s.steps.push_back(s.played[e->vpno[(size_t)i]]);
    std::set<long> after(s.played.begin(), s.played.end());
    for (const XtFwEventEdit& edit : edits) {
        if (edit.add) after.insert((long)edit.at);
        else after.erase((long)edit.at);
    }
    std::vector<long> before(s.played);   // the vpdt's in order already; sorted for the differences all the same
    std::sort(before.begin(), before.end());
    std::set_difference(after.begin(), after.end(), before.begin(), before.end(), std::back_inserter(s.added));
    std::set_difference(before.begin(), before.end(), after.begin(), after.end(), std::back_inserter(s.deleted));
    return s;
}

juce::String PluginWaveEdits::eventsDone(VSynthEmuProcessor& p, int osc, const PluginWaveEdit& given, int depth,
                                         const std::vector<int>& results) {
    const juce::ScopedLock lock(p.bufferLock_);
    PluginWaveEdit& e = p.wave_[osc].edit;
    if (e.events != given.events) return {};   // edited again since: the next encode judges them
    if (!waveEventsStand(given, depth)) {      // the depth moved off theirs: the XT discards them
        waveEventsDrop(e);
        return {};
    }
    if (results.size() != given.events.size()) return {};   // the encode didn't reach the detection
    std::vector<XtFwEventEdit> taken;
    for (size_t i = 0; i < results.size(); ++i)
        if (results[i] == kEventDone) taken.push_back(given.events[i]);
    const juce::String said = waveEventsSaid(given.events, results, e.eventsJudged);   // v657
    e.events = std::move(taken);
    e.eventsJudged = e.events.size();
    return said;
}
