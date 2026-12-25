// A Rhythm Kit in the plugin: see PluginKit.h (v732).
#include "PluginKit.h"
#include "PluginFactoryBank.h"
#include "PluginProcessor.h"
#include "XtFiles.h"
#include "XtFwPatchInit.h"
#include <algorithm>
#include <optional>
#include <ranges>

using xtfile::fail;

namespace {
const juce::Identifier kNumberKey { "kitNumber" }, kStoresKey { "kitStores" };
const juce::Identifier kLastKey { "kitLast" };       // the kit RHYTHM goes back to
const juce::Identifier kPatchBefore { "kitPatch" };  // the patch browsed as RHYTHM was chosen

const char* browsedKey() { return modePatches(PluginMode::vsynth).browsedKey; }

// `file`'s name and what is wrong with it
bool failIn(const juce::File& file, const std::string& what, std::string* why) {
    return fail(why, (file.getFileName().toStdString() + ": " + what).c_str());
}

// A kit's patches as they were read: for a number the project hasn't an initialized one, said in `missing`
struct KitRead {
    std::array<XtPatchFile, kKitPatches> patch;
    juce::StringArray missing;
};

bool readKit(const ProjectPatches& from, int kit, KitRead& out, std::string* why) {
    XtPatchFile init;
    for (int slot = 0; slot < kKitPatches; ++slot) {
        const int number = kitPatchNumber(kit, slot);
        const juce::File file = patchNumbered(from, number);
        XtPatchFile& patch = out.patch[(size_t)slot];
        if (file == juce::File()) {
            if (init.store.empty() && !xtFwPatchInit(init, why)) return false;
            patch = init;
            out.missing.add("patch " + juce::String(number));
            continue;
        }
        const auto bytes = fileBytesOf(file);
        std::string said = "can't be read";
        if (!bytes || !xtPatchRead(bytes->data(), bytes->size(), patch, &said)) return failIn(file, said, why);
    }
    return true;
}

// The folder a project's patches are in
juce::File folderOf(const ProjectPatches& from) {
    return from.patches.isEmpty() ? from.project : from.patches.getFirst().getParentDirectory();
}

std::string refusal(const ProjectPatches& from, int kit) {
    const juce::String numbers = juce::String(kitPatchNumber(kit, 0)) + " to "
                                 + juce::String(kitPatchNumber(kit, kKitPatches - 1));
    return (projectName(from) + " holds no patch of " + kitLabel(kit) + ", " + numbers).toStdString();
}
} // namespace

juce::String kitLabel(int kit) { return "R" + juce::String(kit).paddedLeft('0', 2); }

juce::File patchNumbered(const ProjectPatches& from, int number) {
    const auto its = [number](const juce::File& f) { return slotOfFile(f) == number; };
    const auto at = std::ranges::find_if(from.patches, its);
    return at == from.patches.end() ? juce::File() : *at;
}

bool hasKit(const ProjectPatches& from, int kit) {
    if (kit < 1 || kit > kKits) return false;   // v734: 0's numbers, 488 to 492, are a whole bank's patches
    return std::ranges::any_of(from.patches, [kit](const juce::File& f) {
        const int number = slotOfFile(f).value_or(0);
        return number >= kitPatchNumber(kit, 0) && number < kitPatchNumber(kit, kKitPatches);
    });
}

int firstKit(const ProjectPatches& from) {
    for (int kit = 1; kit <= kKits; ++kit)
        if (hasKit(from, kit)) return kit;
    return 0;
}

void kitToState(juce::ValueTree& state, const PluginKit& kit) {
    if (kit.number == 0) {
        state.removeProperty(kNumberKey, nullptr);
        state.removeProperty(kStoresKey, nullptr);
        return;
    }
    juce::StringArray lines;
    for (const auto& store : kit.stores) lines.add(juce::Base64::toBase64(store.data(), store.size()));
    state.setProperty(kNumberKey, kit.number, nullptr);
    state.setProperty(kStoresKey, lines.joinIntoString("\n"), nullptr);
    state.setProperty(kLastKey, kit.number, nullptr);
}

PluginKit kitFromState(const juce::ValueTree& state) {
    PluginKit kit;
    const int number = state.getProperty(kNumberKey, 0);
    const juce::StringArray lines = juce::StringArray::fromLines(state.getProperty(kStoresKey).toString());
    if (number < 1 || number > kKits || lines.size() != (int)kit.stores.size()) return {};
    for (size_t i = 0; i < kit.stores.size(); ++i) {
        juce::MemoryOutputStream bytes;
        if (!juce::Base64::convertFromBase64(bytes, lines[(int)i]) || bytes.getDataSize() != kXtPatchBytes) return {};
        const auto* b = static_cast<const uint8_t*>(bytes.getData());
        kit.stores[i].assign(b, b + bytes.getDataSize());
    }
    kit.number = number;
    return kit;
}

int PluginKits::playing(const VSynthEmuProcessor& p) { return p.apvts.state.getProperty(kNumberKey, 0); }

bool PluginKits::load(VSynthEmuProcessor& p, const ProjectPatches& from, int kit, std::string* why) {
    if (!p.hasRom()) return fail(why, "a Rhythm Kit needs the firmware image");
    if (!hasKit(from, kit)) return fail(why, refusal(from, kit).c_str());
    KitRead read;
    if (!readKit(from, kit, read, why)) return false;
    PluginKit behind { kit, {} };
    for (size_t i = 0; i < behind.stores.size(); ++i) behind.stores[i] = read.patch[i + 1].store;
    const XtPatchFile& first = read.patch.front();
    const juce::File folder = folderOf(from);
    p.applyPatch(first.name, first.store, currentZoneOf(first.store), folder.getSiblingFile("Wave"), behind,
                 read.missing);
    // The first patch is the one browsed, so a save is over its file; where there is none, the name it would have
    const int number = kitPatchNumber(kit, 0);
    const juce::File own = patchNumbered(from, number);
    const juce::File named = own != juce::File()
        ? own : folder.getChildFile(juce::String(number) + " " + juce::String(first.name) + ".p00");
    p.apvts.state.setProperty(browsedKey(), named.getFullPathName(), nullptr);
    return true;
}

bool PluginKits::enter(VSynthEmuProcessor& p, const ProjectPatches& from, std::string* why) {
    if (playing(p) != 0) return true;
    const int last = p.apvts.state.getProperty(kLastKey, 0);
    const juce::var browsed = p.apvts.state[browsedKey()];
    if (!load(p, from, hasKit(from, last) ? last : std::max(1, firstKit(from)), why)) return false;
    p.apvts.state.setProperty(kPatchBefore, browsed, nullptr);
    return true;
}

bool PluginKits::leave(VSynthEmuProcessor& p, const ProjectPatches& from, std::string* why) {
    if (playing(p) == 0) return true;
    const juce::String before = p.apvts.state[kPatchBefore].toString();
    const juce::File kept = before.isEmpty() ? juce::File() : juce::File(before);
    const juce::File patch = kept.existsAsFile() ? kept : from.patches.getFirst();
    if (patch == juce::File()) return fail(why, (projectName(from) + " holds no patch").toRawUTF8());
    return browsePatch(p, patch) || fail(why, p.getStatusText().toRawUTF8());
}
