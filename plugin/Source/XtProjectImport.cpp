// Patches brought into another project as Import Files brings them: see XtProjectImport.h (v605).
#include "XtProjectImport.h"
#include "XtFiles.h"
#include "XtFwImport.h"
#include "XtFwPatchFile.h"
#include <filesystem>

using xtfile::fail;

namespace {
// [FW] A store's first byte is the work area's state of its number (0x894808e0), 2 an empty slot; the task brings in
// no patch whose read leaves it so (0x8948e330).  Files hold 0 or 1 there (1327 of them, 2026-12-13).
constexpr uint8_t kEmptySlotState = 2;
constexpr char kPatchExtension[] = ".p00";

// Each patch asked for, read into its store as the firmware reads it; none (and why) for a number with no patch or
// a file that isn't one
std::optional<std::vector<std::vector<uint8_t>>> storesOf(const XtProjectSource& source, const XtProject& from,
                                                         const std::vector<int>& slots, std::string* why) {
    std::vector<std::vector<uint8_t>> stores;
    for (const int slot : slots) {
        const XtProjectPatch* patch = xtProjectPatchAt(from, slot);
        if (!patch) {
            fail(why, "no patch at a number asked for");
            return std::nullopt;
        }
        const std::vector<uint8_t> bytes = source.read("Patch", patch->file);
        XtPatchFile read;
        if (!xtPatchRead(bytes.data(), bytes.size(), read, why)) return std::nullopt;
        stores.push_back(std::move(read.store));
    }
    return stores;
}

// The file a wave of `from` at `number` becomes at `to`: its name past its number, its extension; none for none
std::pair<std::string, std::string> waveFiles(const XtProject& from, int number, int to) {
    const XtProjectWave* file = xtProjectWaveAt(from, number);
    if (!file) return {};
    return { file->file, xtSlotFileName(to, file->name, std::filesystem::path(file->file).extension().string()) };
}

// The waves the import gives new numbers, each marked number's (the table's entries past 0 after the numbering)
std::vector<XtImportWave> wavesOf(const XtProject& from, const std::vector<int>& number) {
    std::vector<XtImportWave> out;
    for (size_t old = 1; old < number.size(); ++old) {
        if (number[old] <= 0) continue;
        auto [file, newFile] = waveFiles(from, static_cast<int>(old), number[old]);
        out.push_back({ static_cast<int>(old), number[old], std::move(file), std::move(newFile) });
    }
    return out;
}
} // namespace

std::optional<XtImportPlan> xtProjectImport(const XtProjectSource& fromSource, const XtProject& from,
                                            const std::vector<int>& slots, const XtProject& to, std::string* why) {
    XtImportPlan plan;
    const auto patchTaken = [&to](int n) { return xtProjectPatchAt(to, n) != nullptr; };
    const auto waveTaken = [&to](int n) { return xtProjectWaveAt(to, n) != nullptr; };
    const auto numbers = xtFwImportSlots(static_cast<int>(slots.size()), patchTaken, why);
    if (!numbers) return std::nullopt;
    if (!numbers->room) {
        plan.room = XtImportRoom::noPatchNumbers;
        return plan;
    }
    const auto stores = storesOf(fromSource, from, slots, why);
    if (!stores) return std::nullopt;
    const auto waves = xtFwImportWaves(*stores, waveTaken, why);
    if (!waves) return std::nullopt;
    if (!waves->room) {
        plan.room = XtImportRoom::noWaveNumbers;
        return plan;
    }
    plan.waves = wavesOf(from, waves->number);
    size_t nth = 0;   // the numbers are given in order to the patches the task keeps
    for (size_t k = 0; k < stores->size(); ++k) {
        std::vector<uint8_t> store = (*stores)[k];
        if (store.front() == kEmptySlotState) {
            ++plan.passedOver;
            continue;
        }
        const int number = numbers->slot[nth++];
        const std::string name = xtNameOfFile(xtProjectPatchAt(from, slots[k])->file);
        std::vector<uint8_t> bytes;
        if (!xtFwImportRewrite(store, waves->number, why) || !xtFwPatchFile(store, bytes, why)) return std::nullopt;
        plan.patches.push_back({ slots[k], number, xtSlotFileName(number, name, kPatchExtension), std::move(bytes) });
    }
    return plan;
}
