// Sound Shaper on the processor: see PluginShaper.h (v743).
#include "PluginShaper.h"
#include "PluginAppFolder.h"
#include "PluginKit.h"
#include "PluginPatchFiles.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtEncoded.h"
#include "XtPatch.h"
#include <algorithm>
#include <mutex>

using xtfile::fail;

namespace {

const juce::Identifier kTemplateKey { "shaperTemplate" }, kSetupKey { "shaperSetup" };
constexpr const char* kUpdateKey = "updatePath";
constexpr const char* kDrive = "Z:\\Sound Shaper\\";

// "001 Hard Lead" is "Hard Lead": the XT shows a folder and a file without their numbers
juce::String unnumbered(const juce::String& name) {
    return name.fromFirstOccurrenceOf(" ", false, false);
}

// The drive's templates in its own order [FW 0x89492a50]: "<group>\Patch\<name>.p00", and "<group>\Config\<name>.ssp"
std::vector<ShaperGroup> templateGroups(const XtUpdateFile& update) {
    std::vector<ShaperGroup> groups;
    const std::vector<XtUpdateFile::File> files = update.drive();
    for (const XtUpdateFile::File& file : files) {
        const juce::String path(file.path);
        if (!path.startsWith(kDrive) || !path.endsWithIgnoreCase(".p00")) continue;
        const juce::String name = path.fromLastOccurrenceOf("\\", false, false).dropLastCharacters(4);
        const juce::String folder = path.fromFirstOccurrenceOf(kDrive, false, false)
                                        .upToFirstOccurrenceOf("\\", false, false);
        const std::string setup = (kDrive + folder + "\\Config\\" + name + ".ssp").toStdString();
        const auto there = std::ranges::find(files, setup, &XtUpdateFile::File::path);
        if (groups.empty() || groups.back().name != unnumbered(folder)) groups.push_back({ unnumbered(folder), {} });
        groups.back().templates.push_back(
            { unnumbered(name), file, there == files.end() ? std::nullopt : std::optional(*there) });
    }
    return groups;
}

class ShaperInUse {
public:
    constexpr ShaperInUse() = default;
    ShaperInUse(const ShaperInUse&) = delete;
    ShaperInUse& operator=(const ShaperInUse&) = delete;

    std::shared_ptr<const ShaperLibrary> held(std::string* why) {
        const std::lock_guard<std::mutex> hold(lock_);
        if (library_) return library_;
        const std::vector<std::string> roms = xtSynthRomPaths();
        if (roms.empty()) {
            fail(why, "Sound Shaper needs the V-Synth XT's firmware (ROM...)");
            return nullptr;
        }
        fail(why, "Needs V-SynthXT.rom, the file the ROM was unpacked from");
        for (const juce::File& place : places())
            if (place.existsAsFile() && takeFile(place, roms.front(), why)) return library_;
        return nullptr;
    }

    bool take(const juce::File& update, std::string* why) {
        const std::lock_guard<std::mutex> hold(lock_);
        const std::vector<std::string> roms = xtSynthRomPaths();
        if (roms.empty()) return fail(why, "Sound Shaper needs the firmware first (ROM...)");
        return takeFile(update, roms.front(), why);
    }

private:
    // Beside each copy of rom.2, in the folder over it, where the unpacker is run, in the plugin's, and the one chosen
    static std::vector<juce::File> places() {
        std::vector<juce::File> at;
        for (const std::string& image : xtSynthRomPaths()) {
            const juce::File folder = juce::File(juce::String::fromUTF8(image.c_str())).getParentDirectory();
            at.push_back(folder.getChildFile(PluginShaper::kUpdateName));
            at.push_back(folder.getSiblingFile(PluginShaper::kUpdateName));
        }
        at.push_back(appDir().getChildFile(PluginShaper::kUpdateName));
        if (const juce::String chosen = appSettings()->getValue(kUpdateKey); chosen.isNotEmpty())
            at.emplace_back(chosen);
        return at;
    }

    bool takeFile(const juce::File& file, const std::string& rom, std::string* why) {
        auto made = std::make_shared<ShaperLibrary>();
        if (!made->update.open(file.getFullPathName().toStdString(), why)) return false;
        if (!xtShaperLists(rom, made->lists, why)) return false;
        made->groups = templateGroups(made->update);
        if (made->groups.empty()) return fail(why, "this update holds no Sound Shaper templates");
        library_ = std::move(made);
        return true;
    }

    std::mutex lock_;   // guards the library, every instance's in the process
    std::shared_ptr<const ShaperLibrary> library_;
};

constinit ShaperInUse g_shaper;

const ShaperTemplate* shaperTemplateAt(const ShaperLibrary& library, ShaperPlace at) {
    if (!juce::isPositiveAndBelow(at.group, static_cast<int>(library.groups.size()))) return nullptr;
    const auto& templates = library.groups[static_cast<size_t>(at.group)].templates;
    if (!juce::isPositiveAndBelow(at.index, static_cast<int>(templates.size()))) return nullptr;
    return &templates[static_cast<size_t>(at.index)];
}

} // namespace

std::shared_ptr<const ShaperLibrary> PluginShaper::library(std::string* why) {
    return g_shaper.held(why);
}

bool PluginShaper::choose(const juce::File& update, std::string* why) {
    if (!g_shaper.take(update, why)) return false;
    keepSetting(kUpdateKey, update.getFullPathName());
    return true;
}

bool PluginShaper::load(VSynthEmuProcessor& p, ShaperPlace at, std::string* why) {
    if (PluginKits::playing(p) != 0) return fail(why, "Sound Shaper is a patch's: press PATCH to leave the kit first");
    const auto held = library(why);
    if (!held) return false;
    const ShaperTemplate* chosen = shaperTemplateAt(*held, at);
    if (chosen == nullptr) return fail(why, "no such template");
    const std::vector<uint8_t> bytes = held->update.read(chosen->patch);
    XtPatchFile patch;
    if (!xtPatchRead(bytes.data(), bytes.size(), patch, why)) return false;
    p.applyPatch(patch.name, patch.store, currentZoneOf(patch.store), waveFolder());
    p.apvts.state.setProperty(kTemplateKey, juce::String(chosen->patch.path), nullptr);
    if (!chosen->setup) return true;
    const std::vector<uint8_t> setup = held->update.read(*chosen->setup);
    p.apvts.state.setProperty(kSetupKey, juce::Base64::toBase64(setup.data(), setup.size()), nullptr);
    return true;
}

std::optional<ShaperPlace> PluginShaper::playing(const VSynthEmuProcessor& p) {
    const std::string path = p.apvts.state.getProperty(kTemplateKey).toString().toStdString();
    const auto held = path.empty() ? nullptr : library();
    if (!held) return std::nullopt;
    for (size_t g = 0; g < held->groups.size(); ++g) {
        const auto& templates = held->groups[g].templates;
        const auto at = std::ranges::find(templates, path, [](const ShaperTemplate& t) { return t.patch.path; });
        if (at == templates.end()) continue;
        return ShaperPlace { static_cast<int>(g), static_cast<int>(at - templates.begin()) };
    }
    return std::nullopt;
}

std::optional<XtShaperSetup> PluginShaper::setup(const VSynthEmuProcessor& p) {
    juce::MemoryOutputStream bytes;
    const juce::String kept = p.apvts.state.getProperty(kSetupKey).toString();
    if (kept.isEmpty() || !juce::Base64::convertFromBase64(bytes, kept)) return std::nullopt;
    const auto* from = static_cast<const uint8_t*>(bytes.getData());
    return xtShaperSetup(std::vector<uint8_t>(from, from + bytes.getDataSize()));
}

void PluginShaper::forget(VSynthEmuProcessor& p) {
    p.apvts.state.removeProperty(kTemplateKey, nullptr);
    p.apvts.state.removeProperty(kSetupKey, nullptr);
}

juce::File PluginShaper::waveFolder() {
    return factoryProject(PluginMode::vsynth).getChildFile("Wave");
}

bool PluginShaper::setWave(VSynthEmuProcessor& p, int osc, int number, std::string* why) {
    const juce::File wave = findWave(waveFolder(), number);
    if (!wave.existsAsFile()) return fail(why, "the project holds no such wave");
    p.loadFile(wave, osc);
    return true;
}
