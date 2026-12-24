// The VC-2's waves of a session kept: in a session's state and in a project (PluginVc2Waves.h, v810).
#include "PluginVc2Waves.h"
#include "Vc2WavesInUse.h"
#include "XtFiles.h"
#include "XtProject.h"
#include <algorithm>
#include <utility>

namespace {
constexpr const char* kWaveFolder = "Wave";
// The session's: a child of the state with one of its own a number that isn't the factory's
const juce::Identifier kWavesKey { "vc2Waves" }, kWaveKey { "wave" }, kNumberKey { "number" }, kFileKey { "file" },
    kFromKey { "from" }, kFactoryKey { "factory" };

// A project's numbered wave files in the order rom.4 takes them: its links, then the user's (0x89349d00, 0x89349ef0)
std::vector<juce::File> waveFilesOf(const juce::File& folder) {
    std::vector<juce::File> files;
    for (const juce::File& f : folder.findChildFiles(juce::File::findFiles | juce::File::ignoreHiddenFiles, false))
        if (xtSlotOfName(f.getFileName().toStdString())) files.push_back(f);
    std::ranges::sort(files, {}, [](const juce::File& f) {
        return std::pair(!f.hasFileExtension("w02"), f.getFileName().toLowerCase().toStdString());
    });
    return files;
}

Vc2WaveLibrary projectsLibrary(const std::vector<juce::File>& files, juce::StringArray& said) {
    Vc2WaveLibrary library;
    for (const juce::File& f : files) {
        const std::string name = f.getFileName().toStdString();
        const int number = *xtSlotOfName(name);
        if (library.at(number)) said.add(f.getFileName() + " is left out: its number is taken");
        else if (!library.put(number, vc2WaveOutOf(f, name.substr(kXtSlotDigits))))
            said.add(f.getFileName() + " is left out: not a number from 1 to 127");
    }
    return library;
}

// The factory's number a file is the wave of, 0 for none
int factoryNumber(const Vc2WaveLibrary& factory, const Vc2LibraryFile& file) {
    const auto same = std::ranges::find_if(factory.files(), [&](const auto& f) { return f.second == file; });
    return same == factory.files().end() ? 0 : same->first;
}
} // namespace

bool PluginVc2Waves::readProject(const juce::File& project, std::string* why) {
    const std::vector<juce::File> files = waveFilesOf(project.getChildFile(kWaveFolder));
    if (files.empty()) {
        const std::string name = project.getFileName().toStdString();
        return xtfile::fail(why, (name + " has no waves (Wave)").c_str());
    }
    const std::lock_guard<std::mutex> hold(lock_);
    if (!idle(why)) return false;
    restoring_.emplace();   // a session's of no rows: whatever was missing goes with it
    start({ [files](juce::StringArray& said) { return projectsLibrary(files, said); }, false });
    return true;
}

bool PluginVc2Waves::writeProject(const juce::File& project, std::string* why) const {
    const Now n = now();
    if (n.loading) return xtfile::fail(why, "the VC-2's waves aren't loaded yet");
    if (!n.own) return true;
    const juce::File folder = project.getChildFile(kWaveFolder);
    for (const juce::File& f : waveFilesOf(folder))   // the copies the save just made of the project it's saved from
        if (!f.deleteFile()) return xtfile::fail(why, "the project's waves can't be written");
    const bool written = folder.createDirectory() && std::ranges::all_of(n.library.files(), [&](const auto& f) {
        const juce::File to = folder.getChildFile(juce::String(n.library.fileName(f.first)));
        return to.replaceWithData(f.second.bytes->data(), f.second.bytes->size());
    });
    return written || xtfile::fail(why, "the project's waves can't be written");
}

std::vector<PluginVc2Waves::Row> PluginVc2Waves::rows() const {
    const std::lock_guard<std::mutex> hold(lock_);
    if (waiting_) return *waiting_;
    if (restoring_ && !restoring_->empty()) return *restoring_;
    std::vector<Row> rows = missing_;
    const Vc2WaveLibrary* factory = vc2FactoryWaves();
    if (!now_.own || factory == nullptr) return rows;
    for (int n = 1; n <= Vc2WaveLibrary::kNumbers; ++n) {
        const Vc2LibraryFile *mine = now_.library.at(n), *theirs = factory->at(n);
        const bool lost = std::ranges::find(rows, n, &Row::number) != rows.end();
        if (lost || (!mine && !theirs) || (mine && theirs && *mine == *theirs)) continue;
        if (!mine) rows.push_back({ n, 0, {}, {} });
        else rows.push_back({ n, factoryNumber(*factory, *mine), juce::String(mine->rest), juce::String(mine->from) });
    }
    return rows;
}

void PluginVc2Waves::toState(juce::ValueTree& state) const {
    state.removeChild(state.getChildWithName(kWavesKey), nullptr);
    const std::vector<Row> kept = rows();
    if (kept.empty()) return;
    juce::ValueTree waves(kWavesKey);
    for (const Row& r : kept)
        waves.appendChild({ kWaveKey, { { kNumberKey, r.number }, { kFactoryKey, r.factory }, { kFileKey, r.rest },
                                        { kFromKey, r.from } } }, nullptr);
    state.appendChild(waves, nullptr);
}

std::vector<PluginVc2Waves::Row> PluginVc2Waves::rowsOf(const juce::ValueTree& state) {
    std::vector<Row> rows;
    for (const juce::ValueTree& w : state.getChildWithName(kWavesKey))
        rows.push_back({ w[kNumberKey], w[kFactoryKey], w[kFileKey].toString(), w[kFromKey].toString() });
    return rows;
}

void PluginVc2Waves::fromState(const juce::ValueTree& state) {
    const std::lock_guard<std::mutex> hold(lock_);
    waiting_ = rowsOf(state);
    ++now_.seq;
}

void PluginVc2Waves::restore(const std::vector<Row>& session) {
    if (session.empty() && !now_.own) return missing_.clear();
    restoring_ = session;
    const auto make = [session](juce::StringArray& said) {
        const Vc2WaveLibrary& factory = *vc2FactoryWaves();
        Vc2WaveLibrary library = factory;
        for (const Row& r : session) {
            library.remove(r.number);
            const juce::File file = r.from.isEmpty() ? juce::File() : juce::File(r.from);
            std::optional<Vc2LibraryFile> wave;
            if (const Vc2LibraryFile* link = factory.at(r.factory)) wave = *link;
            else if (file.existsAsFile()) wave = vc2WaveOutOf(file, r.rest.toStdString());
            if (wave && library.put(r.number, *wave)) continue;
            if (r.from.isNotEmpty()) said.add("Wave " + juce::String(r.number) + " isn't at " + r.from);
        }
        return library;
    };
    start({ make, false });
}
