// The processor's processBlock, moved as it stood from PluginProcessor.cpp (v201), which had grown past the kit's
// 300 lines: the XT's players with their sample-accurate MIDI, or without the firmware the loaded file as it is.
#include "PluginProcessor.h"
#include "PluginBuses.h"
#include "PluginParamIds.h"
#include "PluginOutputFinite.h"

namespace {
// The host's transport as a block begins: 0 BPM with no tempo told, moving only where its place is told too
struct HostTransport {
    double bpm = 0.0, ppq = 0.0;
    bool moving = false;
};
HostTransport transportOf(const juce::AudioPlayHead* head) {
    HostTransport t;
    if (head == nullptr) return t;
    if (const auto info = head->getPosition()) {
        t.bpm = info->getBpm().orFallback(0.0);
        if (const auto ppq = info->getPpqPosition()) { t.ppq = *ppq; t.moving = info->getIsPlaying(); }
    }
    return t;
}
}  // namespace

// ─── Process ──────────────────────────────────────────────────────────────────

void VSynthEmuProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                       juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const OutputFinite finite(buffer);       // every way out: no NaN or infinity reaches the host (v454)
    const int numIn = inputBlock(buffer);   // the outside input, left in the first channels for the render (v207)
    auto vc2 = vc2Play_.block();
    // MIDI learn's controllers first, the plugin's alone (v463); in the V-Synth mode, rom.2's edits of the patch (v462)
    const juce::MidiBuffer& host = midi_.ahead(midi, !vc2);
    // The host's transport, for either mode's clock on the host (a host with none, as the Standalone was until v650: the
    // Patch Tempo stands), its tempo for the header's Tempo box whatever plays (v712; v714 the VC-2's too)
    const HostTransport transport = transportOf(getPlayHead());
    modView_.hostTempo(transport.bpm);

    // ── The VC-2 mode: its part plays the block, the editor's messages first (PluginVc2Play.h, v455) ───────
    if (vc2) {
        modView_.none();   // v464: the V-Synth's rings show nothing in the VC-2 mode
        vc2.hostClock(transport.bpm, transport.moving, transport.ppq);
        takeFromEditor([&vc2](const juce::MidiMessage& m) { vc2.message(m); });
        vc2.process(buffer, host, numIn, carrierIn(*this, buffer));   // v800: the sidechain (PluginBuses.h)
        return;
    }

    const int numOut     = std::min(buffer.getNumChannels(), getTotalNumOutputChannels());
    const int numSamples = buffer.getNumSamples();

    // ── The XT's own players: one voice per note, sample-accurate MIDI (PluginRender.cpp) ───────
    if ((xtActive_.load() || playsWaveless()) && numOut > 0) {
        // v683: a zone switch's move taken first, then its parameters, as setControls has always come before the block;
        // they wait a block if the synth can't take it yet, so no block plays them on the zone left
        if (synth_.zonesTaken() != zones_.moves.load()) synth_.takeHandOver();
        if (synth_.zonesTaken() == zones_.moves.load()) {   // v691: a track on MIDI CC on no destination, here alone
            const XtSynth::Controls* heard = hearing_.controls();   // v739: another patch's, over the parameters'
            synth_.setControls(midi_.msmCc.routed(heard != nullptr ? *heard : xtControls()));
        }
        synth_.useBusSink(midi_.edits.read(reads_.fxOn) >= 0.5f);   // looked up once, as the controls are (v664)
        synth_.hostClock(transport.bpm, transport.moving, transport.ppq);
        sampling_.transport(transport.moving, isNonRealtime());   // v722: a take's MIDI trigger, before the block's sound
        const int trip = (int)midi_.edits.read(reads_.tripPad);
        if (trip != tripKnob_) { tripKnob_ = trip; synth_.timeTripKnob(trip); }
        float* L = buffer.getWritePointer(0);
        float* R = numOut > 1 ? buffer.getWritePointer(1) : nullptr;
        if (!R) {
            if ((int)scratch_.size() < numSamples) scratch_.resize((size_t)numSamples);   // normally sized in prepareToPlay
            R = scratch_.data();
        }
        nextEvent_.take([this](int osc, int count) { synth_.setStepCount(osc, count); });   // v690, before the notes
        takeFromEditor([this](const juce::MidiMessage& m) { toSynth(m); });   // the editor's, at the block's start (v201)
        playMidi(buffer, host, numIn, L, R);   // the host's at their frames, the input's spans between (v207)
        modView_.take(synth_);                  // v464: the newest note's sums, for the knobs' rings
        midi_.msmCc.send(synth_.msmState(), midi_.learn);   // v691: the MSM's tracks on MIDI CC, into MIDI learn
        if (numOut == 1) for (int i = 0; i < numSamples; ++i) L[i] = 0.5f * (L[i] + R[i]);
        return;
    }

    // ── Without the firmware: the loaded file as it is ──────────────────────────
    modView_.none();
    playFile(buffer, host, numOut);
}

// The file played without the firmware, a block of it (moved from processBlock as it stood, v454): its channels mixed to
// mono, at the level the XT's voices play, on every output
void VSynthEmuProcessor::playFile(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int numOut)
{
    const int numSamples = buffer.getNumSamples();
    buffer.clear();   // inputBlock left the input in it (v207)
    takeFromEditor([this](const juce::MidiMessage& m) { toFile(m); });
    for (const auto meta : midi) toFile(meta.getMessage());

    if (playbackPos_ < 0 || !wave_[0].loaded.load())
        return;   // nothing to play — buffer is already silent

    // ── Grab the file buffer (non-blocking) ───────────────────────────────────
    juce::GenericScopedTryLock<juce::CriticalSection> lock(bufferLock_);
    if (!lock.isLocked())
        return;   // file is being swapped out — skip this block silently

    const int fileSamples = wave_[0].buffer.getNumSamples();
    const int fileChans   = wave_[0].buffer.getNumChannels();

    if (fileSamples == 0 || fileChans == 0)
        return;

    // ── Fill a mono source block from the file buffer ─────────────────────────
    // Mix file channels down to mono, then fan back out to every output.
    // In the processor's scratch_, not a buffer made each block (v665): no allocation here
    if ((int)scratch_.size() < numSamples) scratch_.resize((size_t)numSamples);   // normally sized in prepareToPlay
    float* mono = scratch_.data();
    juce::AudioBuffer<float> monoIn(&mono, 1, numSamples);   // refers to scratch_, owns nothing
    monoIn.clear();

    int remaining = numSamples;
    int written   = 0;

    while (remaining > 0 && playbackPos_ >= 0)
    {
        const int avail = fileSamples - playbackPos_;
        const int toCopy = std::min(avail, remaining);

        for (int ch = 0; ch < fileChans; ++ch)
            monoIn.addFrom(0, written,
                           wave_[0].buffer, ch,
                           playbackPos_, toCopy,
                           1.0f / float(fileChans));

        playbackPos_ += toCopy;
        written       += toCopy;
        remaining     -= toCopy;

        if (playbackPos_ >= fileSamples)
        {
            playbackPos_  = -1;   // reached end — stop
            activeVoices_ = 0;
            break;
        }
    }

    // ── Fan mono output to all output channels ───────────────────────────────
    for (int ch = 0; ch < numOut; ++ch)
        buffer.copyFrom(ch, 0, monoIn, 0, 0, numSamples);
    buffer.applyGain(0.125f);   // at the level the XT's voices play (XtSynth::busOut), so losing the image isn't 18 dB louder
}

// One message to the synth, as the host's MIDI and the editor's reach it (the block's own chain, v201): the mode
// messages are controllers too.  A host's controller has made its edits of the patch already (PluginMidiIn::ahead)
void VSynthEmuProcessor::toSynth(const juce::MidiMessage& msg) {
    sampling_.heard(msg);   // v722: a take's trigger
    midi_.heard(msg);       // v733: a kit's key picked by playing it
    if (msg.isNoteOn()) synth_.noteOn(msg.getNoteNumber(), msg.getFloatVelocity());
    else if (msg.isNoteOff()) synth_.noteOff(msg.getNoteNumber(), msg.getFloatVelocity());
    else if (msg.isPitchWheel()) synth_.pitchBend(msg.getPitchWheelValue());
    else if (msg.isChannelPressure()) synth_.channelPressure(msg.getChannelPressureValue());
    else if (msg.isAftertouch()) synth_.polyPressure(msg.getNoteNumber(), msg.getAfterTouchValue());
    else if (msg.isController()) synth_.controller(msg.getControllerNumber(), msg.getControllerValue());
}

// One message to the file played without the firmware: a note-on starts it from the top, the last note-off stops it
void VSynthEmuProcessor::toFile(const juce::MidiMessage& msg) {
    if (msg.isNoteOn()) {
        ++activeVoices_;
        playbackPos_ = 0;
    } else if (msg.isNoteOff()) {
        activeVoices_ = std::max(0, activeVoices_ - 1);
        if (activeVoices_ == 0) playbackPos_ = -1;
    } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
        activeVoices_ = 0;
        playbackPos_ = -1;
    }
}
