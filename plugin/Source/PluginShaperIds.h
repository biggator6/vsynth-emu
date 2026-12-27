#pragma once
// Which of the plugin's parameters one of the XT's patch parameters is (v743), for those Sound Shaper's templates
// name: the same units and range, a step a value, each measured by setting the plugin's and reading the patch it gives
// (VSynthEmuShaperTest does it again for every control of every template).
#include <juce_core/juce_core.h>
#include <optional>

// [FW] Wave Number, an OSC's wave in the project, which no parameter of the plugin holds
inline constexpr int kShaperWaveIds[] = { 0x2be, 0x2f2 };

// The OSC whose Wave Number `id` is; none for any other
std::optional<int> shaperWaveOsc(int id);
// The parameter's ID; `line` the COSM's, for a parameter each COSM has.  None for one the plugin has none for
std::optional<juce::String> shaperParameter(int id, std::optional<int> line);
