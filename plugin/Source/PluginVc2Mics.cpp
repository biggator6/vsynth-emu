// The VC-2's eight mic settings in the plugin: see PluginVc2Mics.h (v807).  Checked by VSynthEmuArpPluginTest
// (Vc2MicsTest.cpp) and heard by VSynthEmuVc2PlayTest (Vc2PlayMic.cpp).
#include "PluginVc2Mics.h"
#include "PluginMode.h"
#include "PluginPresetWaves.h"
#include "PluginProject.h"
#include "Vc2Params.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstdint>

namespace {
const juce::Identifier kOnKey { "vc2MicOn" };
constexpr const char* kNameMark = "|";   // a setting in the session: its values, then its name after this
juce::Identifier settingKey(size_t n) { return "vc2Mic" + juce::String(static_cast<int>(n) + 1); }

// The factory project's file in the disk image, empty with none
std::vector<uint8_t> factoryFile() {
    XtDiskImage disk;
    if (!disk.open(presetWavesImage())) return {};
    const std::vector<XtDiskImage::Entry> files = disk.list(modePatches(PluginMode::vc2).factoryProject);
    const auto mine = std::ranges::find(files, std::string(kVc2MicFile), &XtDiskImage::Entry::name);
    return mine != files.end() ? disk.read(*mine) : std::vector<uint8_t>();
}

std::vector<uint8_t> bytesOf(const juce::File& f) {
    juce::MemoryBlock bytes;
    if (!f.loadFileAsData(bytes)) return {};
    const auto* b = static_cast<const uint8_t*>(bytes.getData());
    return { b, b + bytes.getSize() };
}

juce::String settingText(const Vc2MicNamed& m) {
    juce::StringArray values;
    for (const int16_t v : m.setting.values) values.add(juce::String(v));
    return values.joinIntoString(",") + kNameMark + m.name;
}

// False for a text without every value.  More than there are now, a later version's, are passed over
bool settingOf(const juce::String& text, Vc2MicNamed& m) {
    const juce::StringArray values =
        juce::StringArray::fromTokens(text.upToFirstOccurrenceOf(kNameMark, false, false), ",", {});
    if (!text.contains(kNameMark) || values.size() < static_cast<int>(m.setting.values.size())) return false;
    for (size_t i = 0; i < m.setting.values.size(); ++i) {
        const int value = values[static_cast<int>(i)].getIntValue();
        m.setting.values[i] = static_cast<int16_t>(std::clamp<int>(value, INT16_MIN, INT16_MAX));
    }
    m.name = vc2MicName(text.fromFirstOccurrenceOf(kNameMark, false, false).toStdString());
    return true;
}

// Within an ID's range, less its centre as every value here is
int16_t ranged(int id, int value) {
    const XtParamDesc* d = vc2ParamDesc(id);
    return static_cast<int16_t>(d != nullptr ? std::clamp(value, d->min - d->centre, d->max - d->centre) : 0);
}
} // namespace

PluginVc2Mics::Now PluginVc2Mics::now() const {
    const std::lock_guard<std::mutex> hold(lock_);
    return now_;
}

PluginVc2Mics::Asked PluginVc2Mics::asked() const {
    const std::lock_guard<std::mutex> hold(lock_);
    Asked a { now_.bank[static_cast<size_t>(now_.at)].setting, seq_ };
    for (int id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id)
        a.setting.at(id) = ranged(id, a.setting.at(id));
    return a;
}

void PluginVc2Mics::begin() {
    {
        const std::lock_guard<std::mutex> hold(lock_);
        if (now_.ready) return;
    }
    std::vector<uint8_t> file = factoryFile();   // read with nothing held: the editor may be asking
    Vc2MicBank bank = vc2MicDefaults();
    if (!vc2MicRead(file, bank)) file.clear();
    const std::lock_guard<std::mutex> hold(lock_);
    factory_ = bank;
    file_ = std::move(file);
    if (!now_.own) now_.bank = factory_;
    now_.ready = true;
    ++seq_;
}

void PluginVc2Mics::moved() {
    now_.own = true;
    ++seq_;
}

void PluginVc2Mics::choose(int at) {
    const std::lock_guard<std::mutex> hold(lock_);
    now_.at = std::clamp(at, 0, static_cast<int>(kVc2MicSettings) - 1);
    ++seq_;
}

void PluginVc2Mics::set(int id, int value) {
    if (id < Vc2MicSetting::kFirst || id > Vc2MicSetting::kLast) return;
    const std::lock_guard<std::mutex> hold(lock_);
    const int16_t to = ranged(id, value);
    if (!now_.ready || on().setting.at(id) == to) return;
    on().setting.at(id) = to;
    moved();
}

void PluginVc2Mics::rename(const std::string& name) {
    const std::string to = vc2MicName(name);
    const std::lock_guard<std::mutex> hold(lock_);
    if (!now_.ready || on().name == to) return;
    on().name = to;
    moved();
}

bool PluginVc2Mics::readProject(const juce::File& project, std::string* why) {
    Vc2MicBank bank;
    if (!vc2MicRead(bytesOf(project.getChildFile(kVc2MicFile)), bank)) {
        const std::string name = project.getFileName().toStdString();
        return xtfile::fail(why, (name + " has no mic settings (" + kVc2MicFile + ")").c_str());
    }
    const std::lock_guard<std::mutex> hold(lock_);
    now_.bank = bank;
    moved();
    return true;
}

bool PluginVc2Mics::writeProject(const juce::File& project, std::string* why) const {
    const juce::File to = project.getChildFile(kVc2MicFile);
    const std::vector<uint8_t> was = bytesOf(to);
    std::vector<uint8_t> file = was;
    {
        const std::lock_guard<std::mutex> hold(lock_);
        if (!now_.own) return true;
        if (!vc2MicPut(now_.bank, file)) {   // none there, or not one: the factory's, these in it
            file = file_;
            if (!vc2MicPut(now_.bank, file)) return xtfile::fail(why, "there's no mic settings' file to write them in");
        }
    }
    if (file == was || to.replaceWithData(file.data(), file.size())) return true;
    const std::string where = to.getFullPathName().toStdString();
    return xtfile::fail(why, ("the mic settings couldn't be written in " + where).c_str());
}

void PluginVc2Mics::toState(juce::ValueTree& state) const {
    const Now n = now();
    if (n.at != 0) state.setProperty(kOnKey, n.at, nullptr);
    else state.removeProperty(kOnKey, nullptr);
    for (size_t k = 0; k < n.bank.size(); ++k) {
        if (n.own) state.setProperty(settingKey(k), settingText(n.bank[k]), nullptr);
        else state.removeProperty(settingKey(k), nullptr);
    }
}

void PluginVc2Mics::fromState(const juce::ValueTree& state) {
    Vc2MicBank bank;
    bool own = true;
    for (size_t k = 0; k < bank.size(); ++k)
        own = settingOf(state.getProperty(settingKey(k)).toString(), bank[k]) && own;
    const std::lock_guard<std::mutex> hold(lock_);
    now_.at = std::clamp(static_cast<int>(state.getProperty(kOnKey)), 0, static_cast<int>(kVc2MicSettings) - 1);
    now_.own = own;
    now_.bank = own ? bank : factory_;
    ++seq_;
}
