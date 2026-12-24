// The VC-2's waves of a session: see PluginVc2Waves.h (v810).  Its sessions and projects are in PluginVc2WavesKept.cpp.
// Checked by VSynthEmuVc2PlayTest (Vc2PlayWaves.cpp).
#include "PluginVc2Waves.h"
#include "PluginProjectFile.h"
#include "Sh4Interp.h"
#include "Vc2WavesInUse.h"
#include "XtFiles.h"
#include "XtProjectEdit.h"
#include "XtProject.h"
#include <algorithm>
#include <utility>

namespace {
juce::String leftOutSaid(const std::vector<Vc2WaveLeftOut>& left) {
    juce::StringArray said;
    for (const Vc2WaveLeftOut& l : left) said.add(juce::String(l.file) + " is left out: " + l.why);
    return said.joinIntoString("; ");
}
} // namespace

Vc2LibraryFile vc2WaveOutOf(const juce::File& file, const std::string& rest) {
    return { rest, std::make_shared<const std::vector<uint8_t>>(projectFileBytes(file)),
             file.getFullPathName().toStdString() };
}

PluginVc2Waves::~PluginVc2Waves() {
    stop_.store(true);
    if (thread_.joinable()) thread_.join();
}

PluginVc2Waves::Now PluginVc2Waves::now() const {
    const std::lock_guard<std::mutex> hold(lock_);
    return now_;
}

PluginVc2Waves::Waves PluginVc2Waves::waves() const {
    const std::lock_guard<std::mutex> hold(lock_);
    return loaded_ ? loaded_ : vc2WavesShared();
}

void PluginVc2Waves::begin() {
    const std::lock_guard<std::mutex> hold(lock_);
    if (!now_.ready) {
        const Vc2WaveLibrary* factory = vc2FactoryWaves();
        if (factory == nullptr) return;
        now_.library = *factory;
        now_.ready = true;
        ++now_.seq;
    }
    if (!waiting_ || now_.loading) return;
    restore(*std::exchange(waiting_, std::nullopt));
}

bool PluginVc2Waves::idle(std::string* why) const {
    if (now_.ready && !now_.loading && !waiting_) return true;
    return xtfile::fail(why, "the VC-2's waves aren't loaded yet");
}

bool PluginVc2Waves::change(const Change& change, std::string* why) {
    const std::lock_guard<std::mutex> hold(lock_);
    if (!idle(why)) return false;
    Vc2WaveLibrary wanted = now_.library;
    if (!change(wanted)) return xtfile::fail(why, "there's no wave at that number");
    start({ [wanted](juce::StringArray&) { return wanted; }, true });
    return true;
}

bool PluginVc2Waves::importFile(const juce::File& file, std::optional<int> number, std::string* why) {
    const Vc2WaveLibrary library = now().library;
    const std::optional<int> to = number ? number : library.firstEmpty();
    if (!to) return xtfile::fail(why, "every Wave Number is taken");
    if (library.at(*to)) return xtfile::fail(why, "that Wave Number is taken");
    const std::optional<std::string> named = xtImportedWaveFile(*to, file.getFileName().toStdString());
    if (!named) return xtfile::fail(why, "a wave is a .wav, .aif or .vpw file");
    if (!file.existsAsFile()) return xtfile::fail(why, "the file isn't there");
    const Vc2LibraryFile wave = vc2WaveOutOf(file, named->substr(kXtSlotDigits));
    return change([to, &wave](Vc2WaveLibrary& l) { return l.put(*to, wave); }, why);
}

void PluginVc2Waves::start(Job job) {
    if (thread_.joinable()) thread_.join();   // the last one's, ended: none is running
    now_.loading = true;
    ++now_.seq;
    thread_ = std::thread([this, job = std::move(job)] { run(job); });
}

void PluginVc2Waves::run(const Job& job) {
    const Sh4StopScope scope(stop_);
    juce::StringArray said;
    Vc2WaveLibrary library = job.make(said);
    const Vc2WaveLibrary* factory = vc2FactoryWaves();
    std::vector<Vc2WaveLeftOut> left;
    std::string why;
    std::shared_ptr<Vc2LoadedWaves> waves;
    bool loaded = true;
    if (factory == nullptr || !(library == *factory)) {
        waves = std::make_shared<Vc2LoadedWaves>();
        loaded = vc2LoadOwnWaves(library, *waves, left, &why);
    }
    if (!left.empty()) said.add(leftOutSaid(left));
    if (!loaded) said.add("The waves didn't load: " + juce::String(why));
    const std::lock_guard<std::mutex> hold(lock_);
    const bool taken = loaded && (left.empty() || !job.whole);
    missingAfter(library, taken);
    if (taken) {
        now_.library = std::move(library);
        now_.own = waves != nullptr;
        loaded_ = std::move(waves);
    }
    now_.said = said.joinIntoString("; ");
    now_.loading = false;
    ++now_.seq;
}

// Of a session's just read, its waves the library didn't come to hold, or all of it when nothing loaded; of a change,
// those at numbers it left alone
void PluginVc2Waves::missingAfter(const Vc2WaveLibrary& library, bool taken) {
    const std::optional<std::vector<Row>> session = std::exchange(restoring_, std::nullopt);
    if (session && (taken || !session->empty())) {
        missing_ = *session;
        if (taken)
            std::erase_if(missing_, [&](const Row& r) { return r.from.isEmpty() || library.at(r.number) != nullptr; });
        return;
    }
    if (!taken) return;
    std::erase_if(missing_, [&](const Row& r) {
        const Vc2LibraryFile *was = now_.library.at(r.number), *is = library.at(r.number);
        return is != nullptr && (was == nullptr || !(*was == *is));
    });
}
