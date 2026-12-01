// The V-Synth's preset waves a project's link reaches, once a process: see PluginPresetWaves.h (v600).
#include "PluginPresetWaves.h"
#include "XtEncoded.h"
#include "XtPresetWaves.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <vector>

namespace {
// Where the unpacker leaves it, beside both images (research/ghidra_scripts/unpack_firmware.py; PluginRom.cpp's name)
constexpr const char* kDiskImageName = "V-SynthXTDiskImage.bin.0.bin";

// v652: every path the images were taken from, each once: rom.2's, the one its tables came from first, then rom.4's.
// Until v652 rom.2's first path alone, and rom.4's: a host's new instance takes the first copy of rom.2 it finds (the
// app folder's), the copy the user then chooses is the same image and isn't read, and the disk image beside the chosen
// one was found only by way of rom.4 beside it, which from v499 the V-Synth's build never seeks.
std::vector<std::string> imagePaths() {
    std::vector<std::string> out = xtSynthRomPaths();
    for (const std::string& p : xtSynthVc2RomPaths())
        if (std::ranges::find(out, p) == out.end()) out.push_back(p);
    return out;
}

class PresetWavesInUse {
public:
    constexpr PresetWavesInUse() = default;
    PresetWavesInUse(const PresetWavesInUse&) = delete;
    PresetWavesInUse& operator=(const PresetWavesInUse&) = delete;

    bool read(int number, XtWaveFile& wave, std::string* why) {
        std::vector<uint8_t> stream;
        {
            const std::lock_guard<std::mutex> hold(lock_);
            if (!found(why)) return false;
            const XtPresetWave* w = waves_.wave(number);
            if (!w) return xtfile::fail(why, "no such preset wave in the V-Synth's library");
            if (!streamOf(*w, stream)) return xtfile::fail(why, "the disk image's stream can't be read");
        }
        return xtWaveRead(stream.data(), stream.size(), wave, why);
    }

private:
    // The image, sought once for each set of the images' paths (imagePaths), beside each in turn, and again at each
    // link while none is taken (v653: a miss kept for the process left the user's AU without the image put beside
    // its rom.2 after it first looked)
    bool found(std::string* why) {
        const std::vector<std::string> beside = imagePaths();
        if (beside != soughtBeside_ || path_.empty()) {
            soughtBeside_ = beside;
            path_.clear();
            for (const std::string& rom : beside) {
                if (!path_.empty() || rom.empty()) continue;
                take((std::filesystem::path(rom).parent_path() / kDiskImageName).string());
            }
        }
        return !path_.empty() || xtfile::fail(why, "no disk image with the V-Synth's preset waves beside the firmware");
    }

    void take(const std::string& image) {
        XtDiskImage disk;
        if (disk.open(image) && waves_.build(disk)) path_ = image;
    }

    // A wave's stream, its bytes alone, from the image's file
    bool streamOf(const XtPresetWave& w, std::vector<uint8_t>& out) const {
        std::ifstream f(path_, std::ios::binary);
        out.resize(w.bytes);
        return f.seekg(static_cast<std::streamoff>(w.at))
               && f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(w.bytes));
    }

    std::mutex lock_;                            // one load at a time; guards the three below
    std::vector<std::string> soughtBeside_;      // the images' paths the image was last sought beside
    std::string path_;                           // the image taken, empty for none
    XtPresetWaves waves_;                        // its waves' places
};

constinit PresetWavesInUse g_presets;
} // namespace

bool presetWaveRead(int number, XtWaveFile& wave, std::string* why) { return g_presets.read(number, wave, why); }
