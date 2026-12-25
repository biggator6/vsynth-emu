// The VC-2's Patch Palette in the plugin: see PluginVc2Palette.h (v814).  Checked by VSynthEmuArpPluginTest
// (Vc2PaletteTest.cpp).
#include "PluginVc2Palette.h"
#include "PluginProject.h"
#include "PluginProjectFile.h"
#include "XtProject.h"
#include <algorithm>
#include <optional>

namespace {
const juce::Identifier kPaletteKey { "vc2Palette" };   // the session's: a line an entry, its mic setting and its file
constexpr int kMics = 8;

int micOf(int value) { return std::clamp(value, 1, kMics); }

const char* patchEnd() { return modePatches(PluginMode::vc2).extension; }

// A patch of `project` by its slot alone: `there` finds what the file is called
juce::File slotIn(const juce::File& project, int slot) {
    const juce::File inside = project.getChildFile("Patch");
    const std::string name = xtSlotFileName(slot, "Patch", std::string(".") + patchEnd());
    return (inside.isDirectory() ? inside : project).getChildFile(juce::String(name));
}

PluginVc2Palette::Favourites favouritesOf(const Vc2PaletteKept& kept, const juce::File& project) {
    PluginVc2Palette::Favourites all;
    std::ranges::transform(kept, all.begin(), [&project](const Vc2PaletteEntry& e) {
        return PluginVc2Palette::Favourite { e.patch > 0 ? slotIn(project, e.patch) : juce::File(), e.mic };
    });
    return all;
}

// An entry's line, "3 /path/of/001 Name.p02", and back
juce::String lineOf(const PluginVc2Palette::Favourite& f) {
    return juce::String(f.mic) + " " + f.patch.getFullPathName();
}

PluginVc2Palette::Favourite favouriteIn(const juce::String& line) {
    const juce::String path = line.fromFirstOccurrenceOf(" ", false, false);
    return { juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File(), micOf(line.getIntValue()) };
}

// The slot `patch` has in a project that `has` these patches, saved from the ones in `from`; 0 for none
int slotThere(const juce::File& patch, const juce::Array<juce::File>& has, const juce::File& from) {
    const juce::File file = PluginVc2Palette::there(patch);
    if (file == juce::File()) return 0;
    const juce::String name = file.getFileName();
    const auto named = [&name](const juce::File& f) { return f.getFileName() == name; };
    const bool its = file.getParentDirectory() == from || std::ranges::any_of(has, named);
    return its ? slotOfFile(file).value_or(0) : 0;
}
} // namespace

PluginVc2Palette::Now PluginVc2Palette::now() const {
    const std::lock_guard<std::mutex> hold(lock_);
    return now_;
}

void PluginVc2Palette::take(const Favourites& all, bool own) {
    now_.all = all;
    now_.own = own;
    ++now_.seq;
}

void PluginVc2Palette::begin() {
    if (now().ready) return;
    FileBytes file = factoryProjectFile(PluginMode::vc2, kVc2PaletteFile);   // nothing held: the editor may be asking
    Vc2PaletteKept kept;
    if (!vc2PaletteRead(file, kept)) file.clear();   // no disk image: an empty one
    const std::lock_guard<std::mutex> hold(lock_);
    factory_ = favouritesOf(kept, factoryProject(PluginMode::vc2));
    file_ = std::move(file);
    if (!now_.own) take(factory_, false);
    now_.ready = true;
}

void PluginVc2Palette::put(size_t at, const Favourite& f) {
    const std::lock_guard<std::mutex> hold(lock_);
    if (at >= now_.all.size() || !now_.ready) return;
    Favourites all = now_.all;
    all[at] = { f.patch, micOf(f.mic) };
    if (all != now_.all) take(all, true);
}

juce::File PluginVc2Palette::there(const juce::File& patch) {
    if (patch.existsAsFile()) return patch;
    const std::optional<int> slot = slotOfFile(patch);
    if (patch == juce::File() || !slot) return {};
    const juce::Array<juce::File> beside = projectOf(patch, patchEnd()).patches;
    const auto* at = std::ranges::find(beside, slot, slotOfFile);
    return at != beside.end() ? *at : juce::File();
}

bool PluginVc2Palette::readProject(const juce::File& project, std::string* why) {
    Vc2PaletteKept kept;
    if (!vc2PaletteRead(projectFileBytes(project.getChildFile(kVc2PaletteFile)), kept)) {
        if (why != nullptr) *why = project.getFileName().toStdString() + " has no palette (" + kVc2PaletteFile + ")";
        return false;
    }
    const std::lock_guard<std::mutex> hold(lock_);
    take(favouritesOf(kept, project), true);
    return true;
}

bool PluginVc2Palette::writeProject(const juce::File& project, const juce::File& from, int& left,
                                    std::string* why) const {
    left = 0;
    const Now n = now();
    if (!n.own) return true;
    const juce::Array<juce::File> has = projectAt(project, patchEnd()).patches;
    Vc2PaletteKept kept;
    std::ranges::transform(n.all, kept.begin(), [&has, &from](const Favourite& f) {
        return Vc2PaletteEntry { slotThere(f.patch, has, from), f.mic };
    });
    for (size_t at = 0; at < kept.size(); ++at)
        if (kept[at].patch == 0 && n.all[at].patch != juce::File()) ++left;
    FileBytes factory;
    {
        const std::lock_guard<std::mutex> hold(lock_);
        factory = file_;
    }
    return putKept(project, kVc2PaletteFile, factory, kept, vc2PalettePut, "the patch palette", why);
}

void PluginVc2Palette::toState(juce::ValueTree& state) const {
    const Now n = now();
    juce::StringArray lines;
    for (const Favourite& f : n.all) lines.add(lineOf(f));
    if (n.own) state.setProperty(kPaletteKey, lines.joinIntoString("\n"), nullptr);
    else state.removeProperty(kPaletteKey, nullptr);
}

void PluginVc2Palette::fromState(const juce::ValueTree& state) {
    const auto lines = juce::StringArray::fromTokens(state.getProperty(kPaletteKey).toString(), "\n", {});
    Favourites all;
    const bool own = lines.size() == static_cast<int>(all.size());
    if (own) std::ranges::transform(lines, all.begin(), favouriteIn);
    const std::lock_guard<std::mutex> hold(lock_);
    take(own ? all : factory_, own);
}
