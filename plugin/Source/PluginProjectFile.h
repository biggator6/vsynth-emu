#pragma once
// One of the files a project keeps beside its patches (v809, out of PluginVc2Mics.cpp, v807, as a second needed the
// same): the factory project's own out of the disk image, a file's bytes, and one put into a project saved.  Any thread
// but the audio's.
#include "PluginMode.h"
#include <juce_core/juce_core.h>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using FileBytes = std::vector<uint8_t>;

FileBytes factoryProjectFile(PluginMode mode, const char* name);   // empty with no disk image, or no such file in it
FileBytes projectFileBytes(const juce::File& file);                // empty for one that can't be read
// `put` over the project's own file of that name, or over the factory's where it has none, or one `put` refuses; written
// only when it moved.  False, and why, naming `what`, when neither takes it or it can't be written
[[nodiscard]] bool putInProject(const juce::File& to, const FileBytes& factory,
                                const std::function<bool(FileBytes&)>& put, const char* what, std::string* why);
// `kept` whole into the project's own file `name` by its kind's `put` (v814, out of PluginVc2Mics.cpp), as above
template <class Kept>
[[nodiscard]] bool putKept(const juce::File& project, const char* name, const FileBytes& factory, const Kept& kept,
                           bool (*put)(const Kept&, FileBytes&), const char* what, std::string* why) {
    const auto into = [&kept, put](FileBytes& file) { return put(kept, file); };
    return putInProject(project.getChildFile(name), factory, into, what, why);
}
