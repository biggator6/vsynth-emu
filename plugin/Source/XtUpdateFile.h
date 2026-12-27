#pragma once
// The XT's system update as Roland gives it, V-SynthXT.rom (v743; HARDWARE_FIRMWARE.md {#update-file}):
// sections of the flash, each by its address and checked by its sum.  rom.2 is one of the packed images in
// it; what no image holds is rom.2's Z: drive, a table of files that stays in the flash and is read there:
// Sound Shaper's templates, the panel's help.  Read from the user's own file at run time.  No JUCE.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

class XtUpdateFile {
public:
    struct File {
        std::string path;   // "Z:\Sound Shaper\001 Hard Lead\Patch\001 Rock Lead.p00"
        uint32_t at = 0, bytes = 0;
    };
    // False, `why` saying why, for a file that isn't the update or has a section whose sum is wrong
    [[nodiscard]] bool open(const std::string& path, std::string* why = nullptr);
    std::vector<File> drive() const;
    std::vector<uint8_t> read(const File& file) const { return read(file.at, file.bytes); }
    // Bytes of the flash by CPU address; none where the update writes nothing
    std::vector<uint8_t> read(uint32_t at, uint32_t bytes) const;

private:
    struct Section {
        size_t from = 0;
        uint32_t bytes = 0;
    };
    std::vector<uint8_t> data_;
    std::map<uint32_t, Section> sections_;   // by physical address
    uint32_t word(uint32_t at) const;
    std::string text(uint32_t at) const;
};
