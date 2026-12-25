// The RHYTHM menu's tools on the kit playing: see PluginKitTools.h (v735).
#include "PluginKitTools.h"
#include "PluginProcessor.h"
#include "XtFwPatchInit.h"
#include "XtProjectEdit.h"
#include <algorithm>

using xtfile::fail;

bool PluginKitTools::name(VSynthEmuProcessor& p, const juce::String& name, std::string* why) {
    if (PluginKits::playing(p) == 0) return fail(why, "no Rhythm Kit is playing");
    const std::string kept = name.trim().toStdString();
    if (kept.empty()) return fail(why, "a kit's name can't be empty");
    if (kept.size() > (size_t)kKitNameChars) return fail(why, "a kit's name has 12 characters at most");
    if (!std::ranges::all_of(kept, xtEditSayable)) return fail(why, "the XT's file names don't take that character");
    p.patchName_ = juce::String(kept);
    p.apvts.state.setProperty("patchName", p.patchName_, nullptr);
    return true;
}

bool PluginKitTools::init(VSynthEmuProcessor& p, std::string* why) {
    PluginKit behind { PluginKits::playing(p), {} };
    if (behind.number == 0) return fail(why, "no Rhythm Kit is playing");
    XtKitPatches made;
    if (!xtFwKitInit(made, why)) return false;
    for (size_t i = 0; i < behind.stores.size(); ++i) behind.stores[i] = made[i + 1].store;
    const XtPatchFile& first = made.front();
    p.applyPatch(first.name, first.store, currentZoneOf(first.store), juce::File(), behind);   // it names no wave
    return true;
}

void PluginKitTools::nowHere(VSynthEmuProcessor& p) {
    juce::StringArray notes = juce::StringArray::fromTokens(p.patchNote_, ",", "");
    notes.trim();
    for (int slot = 0; slot < kKitPatches; ++slot)
        notes.removeString("patch " + juce::String(kitPatchNumber(PluginKits::playing(p), slot)));
    p.patchNote_ = notes.joinIntoString(", ");
    p.apvts.state.setProperty("patchNote", p.patchNote_, nullptr);
}

juce::String PluginKitTools::whyKept(const ProjectPatches& from, int kit) {
    if (from.project == factoryProject(PluginMode::vsynth)) return "the factory project is read only";
    return hasKit(from, kit) ? juce::String() : projectName(from) + " holds no patch of " + kitLabel(kit);
}

bool PluginKitTools::remove(const ProjectPatches& from, int kit, std::string* why, const KitDiscard& discard) {
    if (const juce::String kept = whyKept(from, kit); kept.isNotEmpty()) return fail(why, kept.toRawUTF8());
    for (int slot = 0; slot < kKitPatches; ++slot) {
        const juce::File file = patchNumbered(from, kitPatchNumber(kit, slot));
        if (file != juce::File() && !discard(file))
            return fail(why, (file.getFileName() + " can't go to the Trash").toRawUTF8());
    }
    return true;
}
