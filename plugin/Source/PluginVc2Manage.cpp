// The VC-2's patches managed: see PluginVc2Manage.h (v804).  Its check is VSynthEmuArpPluginTest's (Vc2ManageTest.cpp).
#include "PluginVc2Manage.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "Vc2ControllerCopy.h"
#include "Vc2PatchFile.h"
#include "Vc2PatchSave.h"
#include <algorithm>

namespace {
bool refuse(std::string* why, const juce::String& what) {
    if (why) *why = what.toStdString();
    return false;
}

const char* const kFactory = "a factory patch stays as it is: Save Project As... makes a project of your own";
} // namespace

bool Vc2Compare::begin(VSynthEmuProcessor& p, const juce::File& patch) {
    const std::vector<uint8_t> edit = on() ? edit_ : p.vc2Play().current();
    const std::string name = on() ? name_ : p.vc2PatchName().toStdString();
    if (!p.loadVc2Patch(patch)) return false;
    edit_ = edit;
    name_ = name;
    heard_ = p.vc2PatchName().toStdString();
    with_ = patch;
    return true;
}

bool Vc2Compare::plays(const VSynthEmuProcessor& p) const { return on() && p.vc2PatchName() == juce::String(heard_); }

void Vc2Compare::end(VSynthEmuProcessor& p) {
    if (!on()) return;
    p.applyVc2Patch(name_, edit_);
    forget();
}

void Vc2Compare::forget() {
    with_ = juce::File();
    edit_.clear();
    name_.clear();
}

bool vc2FactoryPatch(const juce::File& patch) { return patch.isAChildOf(factoryProject(PluginMode::vc2)); }

bool deleteVc2Patch(const juce::File& patch, std::string* why) {
    if (vc2FactoryPatch(patch)) return refuse(why, kFactory);
    if (!patch.existsAsFile()) return refuse(why, "the file isn't there");
    return patch.moveToTrash() || refuse(why, "the file won't go to the Trash");
}

bool copyVc2Controllers(VSynthEmuProcessor& p, const juce::Array<juce::File>& into, std::string* why) {
    if (std::ranges::any_of(into, vc2FactoryPatch)) return refuse(why, kFactory);
    std::vector<std::vector<uint8_t>> stores, files(static_cast<size_t>(into.size()));
    for (const juce::File& f : into) {
        const auto bytes = fileBytesOf(f);
        Vc2PatchFile read;
        std::string how = "it won't read";
        if (!bytes || !vc2PatchRead(bytes->data(), bytes->size(), read, &how))
            return refuse(why, f.getFileName() + ": " + juce::String(how));
        stores.push_back(std::move(read.store));
    }
    if (!vc2ControllerCopy(p.vc2Play().current(), stores, why)) return false;
    for (size_t k = 0; k < stores.size(); ++k)
        if (!vc2PatchWrite(stores[k], files[k], why)) return false;
    for (size_t k = 0; k < files.size(); ++k) {
        const juce::File& f = into.getReference(static_cast<int>(k));
        if (!f.replaceWithData(files[k].data(), files[k].size()))
            return refuse(why, f.getFileName() + " won't write; the patches before it are done");
    }
    return true;
}
