// rom.2's project save after Clean Project, run in the interpreter: see XtFwSave.h (v607).
#include "XtFwSave.h"
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwFileOut.h"
#include "XtFwMachine.h"
#include "XtFwPatchMachine.h"
#include "XtFwWaveLoad.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <string_view>

using xtfile::fail;

namespace {
// [FW] the project object (0x89ce0348): its folder's path, as 0x894920a0 gives it (the one at +0x100 when its byte
// +0x205 is set: not here), and its byte +0x204, set so that the .s00 writers' first check (0x89492000) answers
// without the kernel (0x88008d90, through 0x89486bd0)
constexpr uint32_t kProject = 0x89ce0348, kOtherPath = kProject + 0x205, kOnMedium = kProject + 0x204;
// [FW] a folder's calls: opened (0x89486d50, 0 an error), emptied (0x89484cd0: every file in it deleted, none here),
// closed (0x89486df0), and a folder handle's close (0x894845b0: the save's last call, and a folder list's, 0x8949bbf0)
struct FolderCalls { uint32_t open, empty, close, done; };
constexpr FolderCalls kFolder { 0x89486d50, 0x89484cd0, 0x89486df0, 0x894845b0 };
constexpr uint32_t kFolderHandle = 0x10, kEmptied = 1;
// [FW] the kernel's calls the names reach, which rom.2 doesn't hold: a name's trim (0x88008a10, through 0x894883d0),
// [COR] its trailing spaces off (the factory projects' and Emu_test.prj's files against their patches' names), and a
// display text (0x88008a90)
constexpr uint32_t kTrim = 0x88008a10, kDisplay = 0x88008a90;
// [FW] the parts of the save (0x8948db30), each answering 1 when it saved: the patches' (its writer, 0x8948fc30, run)
// and the waves' (its two writers, (path, key), watched: a user wave's and a link's)
constexpr uint32_t kPatchSave = 0x8948ff90, kWaveSave = 0x89497750, kUserWriter = 0x89496590,
                   kLinkWriter = 0x89496a30, kSaved = 1;
constexpr uint64_t kSaveSteps = 100 * xtfw::kCallSteps;
// [FW] the three .s00 files, in the save's order (0x89477ce0, 0x89477ee0, 0x89477b90): the name each one's reader
// and writer make its path of, its object, its reader and its writer, each given the object
struct SystemFile { uint32_t name, object, reader, writer; };
constexpr std::array<SystemFile, 3> kSystem { { { 0x897a7da0, 0x89979dc0, 0x89493100, 0x894934d0 },
                                                { 0x897a7d00, 0x89979e80, 0x89492190, 0x89492560 },
                                                { 0x897a7d6c, 0x89979d5a, 0x89492ce0, 0x89492ef0 } } };
const SystemFile& systemFile(XtFwSystemFile f) {
    return kSystem[static_cast<size_t>(f)];
}
} // namespace

void xtFwAnswerProject(Sh4& c) {
    c.write(kProject, kXtFwProjectPath, sizeof kXtFwProjectPath);
    c.wr8(kOtherPath, 0);
    c.wr8(kOnMedium, 1);
    c.hook(kFolder.open, [](Sh4& s) { s.ret(kFolderHandle); });
    c.hook(kFolder.empty, [](Sh4& s) { s.ret(kEmptied); });
    c.hook(kFolder.close, [](Sh4& s) { s.ret(0); });
    c.hook(kFolder.done, [](Sh4& s) { s.ret(0); });
    c.hook(kTrim, [](Sh4& s) {
        uint32_t end = s.r[4] + static_cast<uint32_t>(xtfw::machineText(s, s.r[4]).size());
        while (end > s.r[4] && s.rd8(end - 1) == ' ') s.wr8(--end, 0);
        s.ret(s.r[4]);
    });
    c.hook(kDisplay, [](Sh4& s) { s.ret(0); });
}

namespace {
// A path the save wrote, less its folder's: none (and why) for one in another folder
std::optional<std::string> nameIn(const std::string& path, std::string_view folder, std::string* why) {
    const std::string prefix = std::string(kXtFwProjectPath) + std::string(folder);
    if (path.starts_with(prefix)) return path.substr(prefix.size());
    fail(why, ("the save wrote " + path).c_str());
    return std::nullopt;
}

// A part of the save run on `c`, given `arg` (an object; the patches' and waves' parts take none): false (and why) if
// it fails or doesn't answer 1
bool saved(Sh4& c, uint32_t part, uint32_t arg, const char* what, std::string* why) {
    uint32_t r0 = 0;
    if (!c.call(part, { arg }, xtfw::kStack, &r0, kSaveSteps)) return xtFwCallFailed(why, what, c);
    const std::string answered = std::string(what) + ": it answered " + std::to_string(static_cast<int32_t>(r0));
    return r0 == kSaved || fail(why, answered.c_str());
}
} // namespace

std::optional<std::vector<XtFwSavedFile>> xtFwSavePatches(const std::vector<std::vector<uint8_t>>& stores,
                                                          std::string* why) {
    const auto m = xtFwPatchMachine(std::vector<uint8_t>(static_cast<size_t>(kXtPatchBytes), 0), why);
    if (!m || !xtFwPutBank(m->cpu, stores, why)) return std::nullopt;
    xtFwAnswerProject(m->cpu);
    return xtFwSavePatchesOn(m->cpu, why);
}

std::optional<std::vector<XtFwSavedFile>> xtFwSavePatchesOn(Sh4& c, std::string* why) {
    std::vector<xtfw::Written> files;
    xtfw::captureWrites(c, files);
    if (!saved(c, kPatchSave, 0, "the patch save", why)) return std::nullopt;
    std::vector<XtFwSavedFile> out;
    for (xtfw::Written& f : files) {
        const auto name = nameIn(f.path, "Patch\\", why);
        if (!name) return std::nullopt;
        if (f.removed) {
            fail(why, ("the save removed " + f.path).c_str());
            return std::nullopt;
        }
        out.push_back({ *name, std::move(f.bytes) });
    }
    return out;
}

std::optional<std::string> xtFwSaveWave(const std::vector<uint8_t>& file, const std::string& fileName, int slot,
                                        std::string* why) {
    const std::string extension = std::filesystem::path(fileName).extension().string();
    const auto loader = xtfw::loaderFor(extension);
    if (!loader) {
        fail(why, ("no loader for " + fileName).c_str());
        return std::nullopt;
    }
    auto m = std::make_unique<xtfw::Machine>(xtFwRomPath(), file.size() / 2);
    if (!m->ok) {
        fail(why, "no firmware image");
        return std::nullopt;
    }
    Sh4& c = m->cpu;
    xtfw::WaveIn in { file, std::string(kXtFwProjectPath) + "Wave\\" + fileName, 0, *loader };
    if (!xtfw::loadIntoStore(c, in, xtfw::waveKey(slot), why)) return std::nullopt;
    xtFwAnswerProject(c);
    const auto names = xtFwSaveWavesOn(c, why);
    if (!names) return std::nullopt;
    if (names->size() != 1) {
        fail(why, ("the wave save wrote " + std::to_string(names->size()) + " files").c_str());
        return std::nullopt;
    }
    return names->front();
}

std::optional<std::vector<std::string>> xtFwSaveWavesOn(Sh4& c, std::string* why) {
    std::vector<std::string> written;
    for (const uint32_t writer : { kUserWriter, kLinkWriter })
        c.hook(writer, [&written](Sh4& s) {
            written.push_back(xtfw::machineText(s, s.r[4]));
            s.ret(kSaved);
        });
    if (!saved(c, kWaveSave, 0, "the wave save", why)) return std::nullopt;
    std::vector<std::string> names;
    for (const std::string& path : written) {
        auto name = nameIn(path, "Wave\\", why);
        if (!name) return std::nullopt;
        names.push_back(std::move(*name));
    }
    return names;
}

std::vector<std::string> xtFwSystemNames() {
    xtfw::Machine m(xtFwRomPath());
    std::vector<std::string> names;
    if (m.ok)
        for (const SystemFile& f : kSystem) names.push_back(xtfw::machineText(m.cpu, f.name));
    return names;
}

uint32_t xtFwSystemObject(XtFwSystemFile f) {
    return systemFile(f).object;
}

xtfw::WaveIn xtFwSystemIn(Sh4& c, XtFwSystemFile f, const std::vector<uint8_t>& bytes) {
    return { bytes, std::string(kXtFwProjectPath) + xtfw::machineText(c, systemFile(f).name) };
}

bool xtFwSystemRead(Sh4& c, XtFwSystemFile f, xtfw::WaveIn& in, std::string* why) {
    xtFwAnswerProject(c);
    xtfw::answerReads(c, in);
    return saved(c, systemFile(f).reader, systemFile(f).object, "its reader", why);
}

std::optional<std::vector<uint8_t>> xtFwSystemWritten(Sh4& c, XtFwSystemFile f, std::string* why) {
    xtFwAnswerProject(c);
    const std::vector<uint8_t> none;
    xtfw::WaveIn in = xtFwSystemIn(c, f, none);
    xtfw::answerReads(c, in);   // the writer closes by the readers' close
    std::vector<xtfw::Written> files;
    xtfw::captureWrites(c, files);
    if (!saved(c, systemFile(f).writer, systemFile(f).object, "its writer", why)) return std::nullopt;
    if (files.size() != 1 || files.front().removed || files.front().path != in.path) {
        fail(why, ("its writer didn't write " + in.path + " alone").c_str());
        return std::nullopt;
    }
    return std::move(files.front().bytes);
}

std::optional<std::vector<uint8_t>> xtFwSaveSystem(const std::string& name, const std::vector<uint8_t>& bytes,
                                                   std::string* why) {
    xtfw::Machine m(xtFwRomPath());
    if (!m.ok) {
        fail(why, "no firmware image");
        return std::nullopt;
    }
    Sh4& c = m.cpu;
    const auto f = std::ranges::find_if(kSystem, [&c, &name](const SystemFile& s) {
        return xtfw::machineText(c, s.name) == name;
    });
    if (f == kSystem.end()) {
        fail(why, (name + " isn't a file the save writes").c_str());
        return std::nullopt;
    }
    const auto which = static_cast<XtFwSystemFile>(f - kSystem.begin());
    xtfw::WaveIn in = xtFwSystemIn(c, which, bytes);
    if (!xtFwSystemRead(c, which, in, why)) return std::nullopt;
    return xtFwSystemWritten(c, which, why);
}
