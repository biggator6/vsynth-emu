// xt_files' Import Wave (v610, XT_FILES_MAIN; research/LIBRARIAN_PLAN.md d-24; XtProjectEditCheck.h): each test file
// (XtImportTestWaves.h) put alone in a project at the name the model gives it and loaded by rom.2's own project load,
// against the model's import of it into an empty project: taken where the load takes it and refused where it stops
// at it, as {#wave-import-read} reads the .wav loader's answers; named as the load's save names it, as the check's
// table says and as the XT's Import Files names a file whose name it can hold; and its wave, as rom.2's writer writes
// it after the load, the XT's Import Files of the file (d-24: a file copied in as it is is the wave the XT's own import
// makes).  Then the import edit the project edits draw (XtProjectEditCheck.cpp's rows).
#ifdef XT_FILES_MAIN
#include "XtProjectEditCheck.h"
#include "XtFiles.h"
#include "XtFwLoad.h"
#include "XtFwSave.h"
#include "XtFwWaveFile.h"
#include "XtProjectCheck.h"
#include "XtProjectClean.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string_view>

namespace {
namespace fs = std::filesystem;
// The number a file is put at alone
constexpr int kAlone = 1;
// [PUB] what a FAT long name can't hold, beside the XT's own 7-bit printable names: the check's own rule (the model's is
// xtEditSayable), for the files whose names the XT's Import Files names as they are
constexpr std::string_view kFatRefuses = "\\/:*?\"<>|";
constexpr unsigned char kBelowShown = 0x20, kAboveShown = 0x7e;
constexpr int kShown = 4;   // the differences printed
constexpr char kSavedExtension[] = "wav";

struct FileTally {
    int files = 0, made = 0, taken = 0, refused = 0, unlike = 0, read = 0, answers = 0;
    int names = 0, table = 0, xtNamed = 0, xtNames = 0, same = 0, failed = 0, shown = 0, unedited = 0;
    int wrong() const { return unlike + answers + names + table + xtNames + 2 * taken - same - unedited + failed; }
};

bool nameAsItIs(const std::string& name) {
    return std::ranges::none_of(name, [](unsigned char c) {
        return c < kBelowShown || c > kAboveShown || kFatRefuses.find(static_cast<char>(c)) != std::string_view::npos;
    });
}

// The file the load's save names at `number`, none if it names none
std::optional<std::string> savedAt(const XtFwLoaded& loaded, int number) {
    const auto at = std::ranges::find_if(loaded.waves, [number](const std::string& n) {
        return xtSlotOfName(n) == number;
    });
    return at == loaded.waves.end() ? std::nullopt : std::optional<std::string>(*at);
}

// A saved file's record name: past its number, less its extension ("NNN <record>.<ext>", as the save writes it)
std::string savedRecordName(const std::string& saved) {
    const size_t from = static_cast<size_t>(kXtSlotDigits) + 1;
    if (saved.size() < from) return "";
    const size_t dot = saved.rfind('.');
    return dot == std::string::npos || dot < from ? saved.substr(from) : saved.substr(from, dot - from);
}

// A taken file's names and wave: the model's file name as the load's save names it and as the table says; the XT's
// Import Files' name for a file whose name it can hold; the wave written after the load as its Import Files makes it
void heldOne(const XtImportTestWave& w, const XtProjectEdit& model, const XtFwLoaded& load, FileTally& t,
             XtImportFile& out) {
    const std::string ours = xtEditFileName(kAlone, *model.at(XtEditKind::wave, kAlone));
    const std::string theirs = savedAt(load, kAlone).value_or("");
    const std::string extension = fs::path(ours).extension().string();
    out.loaded = savedRecordName(theirs);
    // [FW] the save writes every user wave as a .wav (its writer, 0x89496590; v610: an .aif's and a .vpw's too)
    const std::string asSaved = xtSavedFileName(kAlone, savedRecordName(ours), kSavedExtension);
    const bool nameWrong = asSaved != theirs;
    const bool tableWrong = w.loaded && ours != xtSavedFileName(kAlone, *w.loaded, extension.substr(1));
    const std::string outside = fs::path(w.name).replace_extension(extension).string();
    std::string imported = "(not asked)";
    if (nameAsItIs(xtLoadedName(w.name))) {
        ++t.xtNamed;
        imported = xtFwSaveWave(*w.bytes, outside, kAlone, nullptr).value_or("(none)");
        t.xtNames += imported != asSaved;
    }
    std::vector<uint8_t> wave;
    const auto written = load.written.find(kAlone);
    const bool same = xtFwImportWave(*w.bytes, outside, &wave) && written != load.written.end()
                      && wave == written->second;
    t.same += same;
    std::vector<uint8_t> unedited;   // v703: xtFwWaveFile with nothing set, by the loader the file's name picks
    t.unedited += xtFwWaveFile(*w.bytes, unedited, nullptr, {}, outside) && unedited == wave;
    t.names += nameWrong;
    t.table += tableWrong;
    const bool xtWrong = imported != "(not asked)" && imported != asSaved;
    const XtFileDiff d = written == load.written.end() ? XtFileDiff {} : xtFileDiff(written->second, wave);
    if ((nameWrong || tableWrong || xtWrong || !same) && t.shown++ < kShown)
        std::printf("  %s: ours \"%s\", the load's save \"%s\", the XT's Import Files \"%s\"; its wave %s (%zu bytes "
                    "differ, %zu to %zu, of %zu and %zu)\n", w.name.c_str(), ours.c_str(), theirs.c_str(),
                    imported.c_str(), same ? "the same" : "unlike the XT's import of it", d.bytes, d.first, d.last,
                    written == load.written.end() ? 0 : written->second.size(), wave.size());
}

XtImportFile oneFile(const XtImportTestWave& w, const XtProjectEdit& empty, const std::vector<uint8_t>& store,
                     FileTally& t) {
    ++t.files;
    XtImportFile out { w, false, "" };
    const std::string inFolder = xtImportedWaveFile(kAlone, w.name).value_or(xtSlotFileName(kAlone, w.name, ""));
    std::string why;
    const auto load = xtFwLoadProject(XtOneWave(inFolder, w.bytes.get()), store, &why, { kAlone });
    if (!load) {
        ++t.failed;
        std::printf("  %s: rom.2's load failed: %s\n", w.name.c_str(), why.c_str());
        return out;
    }
    out.taken = load->refusal == 0 && savedAt(*load, kAlone);
    const int answer = out.taken ? 1 : load->refusal;
    XtProjectEdit model = empty;
    std::string refusedWhy;
    const bool took = model.importWave(*w.bytes, w.name, kAlone, XtEditPlace::over, &refusedWhy);
    t.taken += out.taken;
    t.refused += !out.taken;
    t.unlike += took != out.taken;
    t.read += w.answer.has_value();
    t.answers += w.answer && answer != *w.answer;
    if ((took != out.taken || (w.answer && answer != *w.answer)) && t.shown++ < kShown)
        std::printf("  %s: the load %s (%d), the model %s (%s)\n", w.name.c_str(), out.taken ? "takes it" : "doesn't",
                    load->refusal, took ? "takes it" : "doesn't", refusedWhy.c_str());
    if (took && out.taken) heldOne(w, model, *load, t, out);
    return out;
}
} // namespace

std::vector<XtImportFile> xtImportFiles(const std::string& rom, int& wrong) {
    std::vector<XtImportFile> out;
    FileTally t;
    std::string why;
    const auto store = xtEmptyBankStore(&why);
    const auto empty = XtProjectEdit::open(XtOneWave("", nullptr), &why);
    if (!store || !empty) {
        std::printf("import wave files: not run: %s\n", why.c_str());
        ++wrong;
        return out;
    }
    for (const XtImportTestWave& w : xtImportTestWaves(rom)) {
        t.made += w.made;
        out.push_back(oneFile(w, *empty, *store, t));
    }
    std::printf("import wave files: %d files (%d made, %d found beside the projects), each alone in a project "
                "at the name the model gives it, loaded by rom.2: %d taken, %d refused; the model's import %d "
                "unlike the load; %d of the %d answers {#wave-import-read} reads unlike; named: %d unlike the "
                "load's save (a .wav, as it saves every user wave), %d unlike the table, %d of the %d whose names "
                "the XT's Import Files holds unlike its name; d-24: %d of %d taken, as rom.2's writer writes them "
                "after the load, the XT's Import Files of the file; %d of them xtFwWaveFile's with nothing set (v703, "
                "its loader by the name); %d failed\n",
                t.files, t.made, t.files - t.made, t.taken, t.refused, t.unlike, t.answers, t.read, t.names, t.table,
                t.xtNames, t.xtNamed, t.same, t.taken, t.unedited, t.failed);
    wrong += t.wrong();
    return out;
}

bool xtImportEdit(XtEditRun& r) {
    if (r.imports.empty()) return false;
    const XtImportFile& f = r.imports[static_cast<size_t>(r.rng.range(0, static_cast<int>(r.imports.size()) - 1))];
    const XtEditDrop drop = xtEditDrawDrop(r, XtEditKind::wave);
    const bool took = r.model.importWave(*f.wave.bytes, f.wave.name, drop.to, drop.place);
    XtEditOracleFile file { f.wave.bytes, f.wave.name, f.loaded, std::nullopt, std::nullopt, {}, {} };
    const bool expected = f.taken && r.oracle.importWave(std::move(file), drop);
    xtEditAgree(r, took, expected);
    return took && expected;
}
#endif
