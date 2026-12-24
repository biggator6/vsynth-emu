#include "PluginProcessor.h"
#include "PluginLibrary.h"   // v613: the LIBRARY page's projects, which the processor keeps
#include "UiEditor.h"
#include "PluginPatchFiles.h"
#include "PluginParamIds.h"
#include "XtPatch.h"
#include "XtVpwFormat.h"

// ─── Constructor / Destructor ─────────────────────────────────────────────────

VSynthEmuProcessor::VSynthEmuProcessor(PluginMode mode)
    // Instrument: a stereo input for the EXT IN OSCs (v207; a host may turn it off), and a stereo output.  The VC-2's
    // mic is the same input.  The parameters the mode's (v499)
    : PluginProcessorBase(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "VSynthEmu", createParameterLayout(mode)),
      mode_(mode)
{
    for (auto& e : fxEdits_) e.store(kFxNoEdit, std::memory_order_relaxed);
    formatManager_.registerBasicFormats();   // WAV, AIFF, OGG, FLAC
    formatManager_.registerFormat(new XtVpwFormat(), false);

    for (const auto& id : Params::encodeParamIds())
        apvts.addParameterListener(id, this);
    bindControlReads();   // before anything reads the controls (PluginControlsRead.cpp, v664)
    findRom();
}

// The control thread: the driver is quick, a hundred times a second is plenty, and nothing it does holds up the audio.
class VSynthEmuProcessor::FxThread : public juce::Thread {
public:
    explicit FxThread(VSynthEmuProcessor& p) : juce::Thread("XT effects"), owner(p) {}
    // The effects' tick, then the VC-2 mode's: its part and the patch it plays (PluginVc2Play.h, v455), and from v458 its
    // own effects; the V-Synth's ticked in the V-Synth mode alone, as only its audio takes what their driver sends
    void run() override {
        while (!threadShouldExit()) {
            if (!owner.vc2Play_.vc2()) owner.fxTick();
            owner.vc2Play_.tick();
            wait(10);
        }
    }
private:
    VSynthEmuProcessor& owner;
};

// fxTick, the effects' parameters by the firmware's ID and the catalog are in PluginEffects.cpp (v172, v207)
void VSynthEmuProcessor::fxManualTicks() {
    fxManual_ = true;
    if (fxThread_) fxThread_->stopThread(2000);
    fxThread_.reset();
}

VSynthEmuProcessor::~VSynthEmuProcessor() {
    if (fxThread_) fxThread_->stopThread(2000);
    fxThread_.reset();
    for (const auto& id : Params::encodeParamIds())
        apvts.removeParameterListener(id, this);
    encodePool_.removeAllJobs(true, -1);   // no deadline: each job hears the stop and ends (PluginEncodes.cpp, v185)
}

// The firmware image's search and the plugin's own folder are in PluginRom.cpp and PluginAppFolder.cpp (v198)

// ─── Lifecycle ────────────────────────────────────────────────────────────────

void VSynthEmuProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    synth_.prepare(sampleRate);
    hostIn_.prepare(sampleRate, synth_.input);   // the outside input at this rate, feeding the EXT IN OSCs (v207)
    vc2Play_.prepare(sampleRate, samplesPerBlock);   // the VC-2's part, its input and output at this rate (v455)
    scratch_.assign((size_t)std::max(samplesPerBlock, 1) * 2, 0.0f);
    if (!fxThread_ && !fxManual_) { fxThread_ = std::make_unique<FxThread>(*this); fxThread_->startThread(); }
    playbackPos_  = -1;
    activeVoices_ = 0;
}

void VSynthEmuProcessor::releaseResources() {}

// ─── File Loading ─────────────────────────────────────────────────────────────
// A V-Synth wave known by its first chunks: isVSynthWave, PluginPatchFiles.cpp (v600)

// The wave's own settings to OSC `osc`'s parameters.
void VSynthEmuProcessor::waveToParameters(const XtWaveFile& wave, int osc) {
    XtSynth::Controls c = xtControls();
    xtWaveOntoControls(wave, osc ? c.osc2 : static_cast<XtSynth::OscControls&>(c));
    const XtSynth::OscControls& o = osc ? c.osc2 : c;
    const auto set = [this, osc](const juce::String& id, float v) {
        auto* p = apvts.getParameter(Params::oscId(osc, id));
        if (p) p->setValueNotifyingHost(p->convertTo0to1(v));
    };
    set(Params::kRootKey, (float)o.rootKey);
    set(Params::kOrigTempo, (float)o.origTempo / 10000.0f);
    set(Params::kLoopStart, o.loopStart * 100.0f);
    set(Params::kLoopEnd, o.loopEnd * 100.0f);
    set(Params::kLoopMode, (float)o.loopMode);
    set(Params::kLoop, o.loop ? 1.0f : 0.0f);
}

// A V-Synth wave's audio into OSC `osc`.  What the wave says of itself goes with it to each encode.
void VSynthEmuProcessor::takeWave(const XtWaveFile& wave, const juce::File& file, int osc) {
    juce::AudioBuffer<float> audio = waveAudio(wave);   // PluginPatchFiles.cpp (v683: shared with a zone switch)
    {
        juce::CriticalSection::ScopedLockType lock(bufferLock_);
        LoadedWave& w = wave_[osc];
        w.buffer = std::move(audio);
        w.rate = 44100.0;
        w.bits = 16;
        w.ownType = wave.encodeType;
        w.own = wave;
        w.own.pcm.clear();
        w.isOwn = true;
        w.loaded.store(true);
    }
    if (osc == 0) { playbackPos_ = -1; activeVoices_ = 0; }
    wave_[osc].name = file.getFileName();
    apvts.state.setProperty(osc ? "loadedFilePath2" : "loadedFilePath", file.getFullPathName(), nullptr);
    reencode(osc);
}

void VSynthEmuProcessor::unloadWave(int osc) {
    LoadedWave& w = wave_[osc];
    {
        juce::CriticalSection::ScopedLockType lock(bufferLock_);
        w.loaded.store(false);
        w.buffer.setSize(0, 0);
        w.isOwn = false;
        w.ownType = -1;
    }
    w.supersede();                 // an encode under way comes to nothing, and stops (v706)
    if (osc == 0) { playbackPos_ = -1; activeVoices_ = 0; }
    w.name.clear();
    ++waveViewGen_[osc];           // v728: the editor's drawings of it go
    apvts.state.setProperty(osc ? "loadedFilePath2" : "loadedFilePath", juce::String(), nullptr);
    synth_.setSample(nullptr, osc);
    PluginWaveEdits::learnSpan(*this, osc);   // v699: a learnt Start Offset over the whole range again
}

void VSynthEmuProcessor::loadFile(const juce::File& file, int osc, bool waveSettings)
{
    if (waveSettings) PluginWaveEdits::forget(*this, osc);   // v479: a new wave; a restore keeps the edit it set
    if (xtSynthRomReady() && isVSynthWave(file)) {
        XtWaveFile wave;
        std::string why;
        if (readVSynthWave(file, wave, &why)) {
            if (waveSettings) waveToParameters(wave, osc);
            takeWave(wave, file, osc);
            return;
        }
        setStatus(file.getFileName() + ": " + juce::String(why));
    }

    std::unique_ptr<juce::AudioFormatReader> reader(
        formatManager_.createReaderFor(file));

    if (!reader)
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            "Load Error",
            (file.hasFileExtension("vpw") && !xtSynthRomReady() ? "A .vpw needs the firmware image: " : "Could not read: ") + file.getFileName());
        return;
    }

    const int totalSamples = static_cast<int>(reader->lengthInSamples);
    const int numChans     = static_cast<int>(reader->numChannels);

    juce::AudioBuffer<float> newBuffer(numChans, totalSamples);
    reader->read(&newBuffer, 0, totalSamples, 0, true, true);

    {
        juce::CriticalSection::ScopedLockType lock(bufferLock_);
        LoadedWave& w = wave_[osc];
        w.buffer = std::move(newBuffer);
        w.rate = reader->sampleRate;
        w.bits = reader->usesFloatingPointData ? 16 : (int)reader->bitsPerSample;   // float WAVs: rounded
        w.ownType = reader->metadataValues.getValue(XtVpwFormat::kEncodeType, "-1").getIntValue();
        w.isOwn = false;
        w.loaded.store(true);
    }

    if (osc == 0) {
        playbackPos_  = -1;
        activeVoices_ = 0;
    }
    wave_[osc].name = file.getFileName();

    // Persist the file path so it survives DAW project reload
    apvts.state.setProperty(osc ? "loadedFilePath2" : "loadedFilePath", file.getFullPathName(), nullptr);
    reencode(osc);
}

// ─── A V-Synth patch ─────────────────────────────────────────────────────────
// Read from its file, its folder kept, in PluginPatchFiles.cpp (v198); applyPatch in PluginPatchApply.cpp (v683)

// ─── Encoding ─────────────────────────────────────────────────────────────────

void VSynthEmuProcessor::setStatus(const juce::String& s) {
    const juce::ScopedLock l(statusLock_);
    status_ = s;
}

juce::String VSynthEmuProcessor::getStatusText() const {
    const juce::ScopedLock l(statusLock_);
    return status_;
}

// Encodes the loaded file as the XT would (XtSynth.h) on the pool thread;
// a newer request discards an older result.
void VSynthEmuProcessor::reencode(int osc) {   // the encode itself is in PluginEncodes.cpp (v185)
    const int choice = (int)apvts.getRawParameterValue(Params::oscId(osc, Params::kEncodeType))->load();
    const int depth  = (int)apvts.getRawParameterValue(Params::oscId(osc, Params::kEncodeDepth))->load();
    encodeWave(osc, choice, depth);
}

void VSynthEmuProcessor::handleAsyncUpdate() {
    for (int k = 0; k < 2; ++k)
        if (wave_[k].reencode.exchange(false)) reencode(k);
    PluginWaveEdits::loadSaved(*this);   // v678: a Save Wave that went, its file put on the OSC
}

// ─── Parameters ───────────────────────────────────────────────────────────────

void VSynthEmuProcessor::parameterChanged(const juce::String& paramID, float /*newValue*/) {
    if (zones_.switching.load()) return;   // v683: a zone switch's own Encode Type and Depth, its waves encoded already
    for (int k = 0; k < 2; ++k)
        if (paramID == Params::oscId(k, Params::kEncodeType) || paramID == Params::oscId(k, Params::kEncodeDepth)) {
            wave_[k].reencode.store(true);
            triggerAsyncUpdate();
            return;
        }
}

// The state, getStateInformation and setStateInformation, is in PluginState.cpp (v172).

// ─── Editor / Entry Point ─────────────────────────────────────────────────────

juce::AudioProcessorEditor* VSynthEmuProcessor::createEditor() {
    return new SynthEditor(*this);   // D (research/UI_DESIGN.md), from v196
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new VSynthEmuProcessor();
}

// The Matrix's lists and the controller assigns' names are with the layout, PluginParams.cpp (v455)
