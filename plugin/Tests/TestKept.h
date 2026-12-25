#pragma once
// What a project's file keeps, read back for a check (v814, out of Vc2ChordsTest.cpp): the kind of it by its own read and
// put, `Kept` what they carry.
#include "../Source/PluginProject.h"
#include <cstdint>
#include <optional>
#include <vector>

using KeptBytes = std::vector<uint8_t>;

template <class Kept> std::optional<Kept> keptIn(const juce::File& file, bool (*read)(const KeptBytes&, Kept&)) {
    Kept kept;
    const auto bytes = fileBytesOf(file);
    return bytes && read(*bytes, kept) ? std::optional(kept) : std::nullopt;
}

// `is` unlike `was`, and alike once what `was` kept is put back in it: nothing else of the file moved
template <class Kept>
bool onlyKeptMoved(const juce::File& was, const juce::File& is, bool (*read)(const KeptBytes&, Kept&),
                   bool (*put)(const Kept&, KeptBytes&)) {
    const auto a = fileBytesOf(was);
    auto b = fileBytesOf(is);
    const std::optional<Kept> had = keptIn<Kept>(was, read);
    return a && b && had && *a != *b && put(*had, *b) && *a == *b;
}
