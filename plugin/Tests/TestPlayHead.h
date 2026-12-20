#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// A host's transport for a test, as it stands at each block: the tempo, the place in quarter notes and whether it moves
// (PluginTest.cpp's, shared from v712); a tempo of 0 tells none
struct TestPlayHead : juce::AudioPlayHead {
    double bpm = 0.0, ppq = 0.0;
    bool moving = false;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo i;
        if (bpm > 0.0) i.setBpm(bpm);
        i.setPpqPosition(ppq);
        i.setIsPlaying(moving);
        return i;
    }
    // v714: a block of `frames` at `rate` played, its place moved on while it runs
    void passed(int frames, double rate) {
        if (moving) ppq += frames / rate * bpm / 60.0;
    }
};
