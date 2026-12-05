// The parameters the audio thread reads, each looked up once (PluginControlReads.h, v664).
#include "PluginControlReads.h"
#include "PluginParamIds.h"

BlockReads::BlockReads(const juce::AudioProcessorValueTreeState& s)
    : oscType(s.getRawParameterValue(Params::kOscType)),
      osc2Switch(s.getRawParameterValue(Params::oscId(1, Params::kOscSwitch))),
      extInType(s.getRawParameterValue("fxExtInType")),
      fxOn(s.getRawParameterValue(Params::kFxOn)),
      tripPad(s.getRawParameterValue(Params::kTripPad)) {}

// A read past the list's end, which only readers whose order had changed since the list was made could make: counted,
// so tookAll says no, and a zero's value in place of memory that isn't the list's
ControlReads::Raw ControlReads::Run::past() {
    static const std::atomic<float> zero { 0.0f };
    ++at_;
    return &zero;
}
