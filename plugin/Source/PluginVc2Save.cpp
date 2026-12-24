// A VC-2 patch saved: see PluginVc2Save.h (v802).  Its check is VSynthEmuArpPluginTest's VC-2 patch part
// (Vc2PatchSaveTest.cpp).
#include "PluginVc2Save.h"
#include "PluginProcessor.h"
#include "Vc2PatchFile.h"
#include "Vc2PatchSave.h"

// The store as the parameters stand now: a move the control thread hasn't taken yet is taken here
std::vector<uint8_t> PluginVc2Play::current() {
    const std::lock_guard<std::mutex> hold(controlLock_);
    keepStore();
    return keeper_.none ? vc2DefaultStore() : keeper_.work;
}

// The patch under another name: no edit's message and no patch given again, so held notes go on
void PluginVc2Play::rename(const std::string& name) {
    const std::lock_guard<std::mutex> hold(controlLock_);
    keepStore();
    beginKept();
    vc2PatchStoreRename(keeper_.work, name);
    const std::lock_guard<std::mutex> patch(patch_.lock);
    if (patch_.gen != keeper_.gen) return;   // another patch came: the name isn't its
    patch_.store = keeper_.work;
    patch_.name = vc2PatchStoreName(keeper_.work);
}

bool vc2PatchFileOf(VSynthEmuProcessor& p, const juce::String& name, std::vector<uint8_t>& file, std::string* why) {
    if (!vc2PatchFilesLoaded()) {
        if (why) *why = "a VC-2 patch needs the VC-2's firmware image";
        return false;
    }
    std::vector<uint8_t> store = p.vc2Play().current();
    vc2PatchStoreRename(store, name.toStdString());
    return vc2PatchWrite(store, file, why);
}

bool saveVc2Patch(VSynthEmuProcessor& p, const juce::String& name, const juce::File& file, std::string* why) {
    std::vector<uint8_t> bytes;
    if (!vc2PatchFileOf(p, name, bytes, why)) return false;
    if (!file.replaceWithData(bytes.data(), bytes.size())) {
        if (why) *why = "the file can't be written";
        return false;
    }
    p.vc2Play().rename(name.toStdString());
    return true;
}
