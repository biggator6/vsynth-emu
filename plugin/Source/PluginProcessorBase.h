#pragma once
// What the processor answers a host the same whatever it plays (v721: out of PluginProcessor.h as it stood, at its line
// limit): its name, that it takes MIDI and sends none, its tail, and its one program.
#include <juce_audio_processors/juce_audio_processors.h>

class PluginProcessorBase : public juce::AudioProcessor {
public:
    using juce::AudioProcessor::AudioProcessor;

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "V-Synth Emu"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }

    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
};
