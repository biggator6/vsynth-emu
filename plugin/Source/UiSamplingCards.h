#pragma once
// The SAMPLING page's cards of settings (v724, out of UiSamplingPage.cpp): SETTINGS, PRE-EFFECT and METRONOME, a row
// each, their switches and knobs a table each, in the order PluginSampling's settings stand and the page lays them.
#include "UiSamplingRows.h"
#include <array>
#include <span>

struct SamplingCard {
    const char* title;
    PluginSampling::Setting first;   // its settings, up to the next card's first
    std::span<const SamplingRows::SwitchDef> switches;
    std::span<const SamplingRows::DialDef> dials;
};
inline constexpr size_t kSamplingCards = 3;
const std::array<SamplingCard, kSamplingCards>& samplingCards();
