#pragma once
// The VC-2's eight mic settings as rom.4 keeps them (v807; HARDWARE_FIRMWARE.md {#vc2-mic-settings}): a name of eight
// characters and the 33 values of Vc2MicSetting, packed by rom.4's own descriptors, in a project's "VC-2 Template.s00".
// Any thread; nothing is read or put before rom.4's parameters are in (vc2LoadParams).
#include "Vc2MicSetting.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

inline constexpr size_t kVc2MicSettings = 8, kVc2MicNameLength = 8;   // [FW] the file's records; IDs 0x4f7 to 0x4fe
inline constexpr const char* kVc2MicFile = "VC-2 Template.s00";       // [FW] its name in a project's folder

struct Vc2MicNamed {
    std::string name;   // without the spaces that fill it
    Vc2MicSetting setting;
    bool operator==(const Vc2MicNamed&) const = default;
};
using Vc2MicBank = std::array<Vc2MicNamed, kVc2MicSettings>;

// A name as the file can hold it: printable characters, others a space, the first eight
std::string vc2MicName(const std::string& typed);
// The setting that leaves the mic as it comes (v806): rom.4's defaults with the EQ flat, its type OFF.  All zeros before
// rom.4's parameters are in
Vc2MicSetting vc2MicFlat();
// Every setting at rom.4's defaults, the EQ flat, named by its number: what stands where no file is to be had
Vc2MicBank vc2MicDefaults();
// The eight out of a file's bytes; false for one that isn't such a file, `out` left as it was
[[nodiscard]] bool vc2MicRead(const std::vector<uint8_t>& file, Vc2MicBank& out);
// The eight into a file's bytes, over its own, everything else of it as it was; false as above, nothing written
[[nodiscard]] bool vc2MicPut(const Vc2MicBank& bank, std::vector<uint8_t>& file);
