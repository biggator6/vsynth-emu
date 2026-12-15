// A patch saved as the firmware saves one: see XtFwPatchFile.h (v602).
#include "XtFwPatchFile.h"
#include "XtFirmware.h"
#include "XtFwFileOut.h"
#include "XtFwMachine.h"
#include "XtFwPatchMachine.h"
#include <memory>

using xtfile::fail;

namespace {
// [FW] rom.2's own: the setters of the two banks, the store's file layout, and the .p00 writer (path, file layout),
// its file calls answered by XtFwFileOut's hooks
constexpr uint32_t kSet = 0x894818b0, kSetTyped = 0x89481e20, kToFile = 0x8947de90, kWriter = 0x8948fc30;
// [FW] the descriptor banks: 12 bytes an ID from 0x897a167c, 8 from 0x897a56d8 for the IDs past them
constexpr uint32_t kDescs = 0x897a167c, kDescBytes = 12, kTypedDescs = 0x897a56d8, kTypedBytes = 8;
// Where the harness puts them (XtFwMachine.h's memory, as xtFwPatchStore uses it)
constexpr uint32_t kStore = xtfw::kSamp, kFile = xtfw::kSamp + 0x2000, kPath = xtfw::kSamp + 0x4000;
constexpr char kPathText[] = "A:\\SAVE.P00";
static_assert(kStore == kXtFwPatchStore);
// [FW] the patch name's IDs, a character each, spaces past its end (0x89483310 sets a loaded patch's so)
constexpr int kNameFirst = 0x103, kNameChars = 12;

// One value by its bank's setter, on the store at kStore; false for an ID outside a patch or a call that fails
bool setOne(Sh4& c, const XtPatchSet& v, std::string* why) {
    const bool typed = v.id >= kXtDescIds;
    const XtTypedDesc* t = typed ? xtTypedDesc(v.id) : nullptr;
    const int section = xtPatchSection(typed && t ? v.base + t->slot : v.id, v.zone, v.cosm);
    if (section < 0 || (typed && !t)) return fail(why, "an ID outside a patch");
    const uint32_t at = kStore + static_cast<uint32_t>(section), value = static_cast<uint32_t>(v.value);
    const uint32_t desc = kDescs + kDescBytes * static_cast<uint32_t>(typed ? v.base : v.id);
    const uint32_t typedDesc = kTypedDescs + kTypedBytes * static_cast<uint32_t>(v.id - kXtDescIds);
    const bool ok = typed ? c.call(kSetTyped, { at, desc, typedDesc, value }, xtfw::kStack)
                          : c.call(kSet, { at, desc, value }, xtfw::kStack);
    return ok || xtFwCallFailed(why, "the firmware's setter failed", c);
}
} // namespace

bool xtFwCallFailed(std::string* why, const char* what, const Sh4& c) {
    if (why) *why = std::string(what) + ": " + c.error();
    return false;
}

std::unique_ptr<xtfw::Machine> xtFwPatchMachine(const std::vector<uint8_t>& store, std::string* why) {
    if (store.size() != static_cast<size_t>(kXtPatchBytes)) {
        fail(why, "not a patch's store");
        return nullptr;
    }
    auto m = std::make_unique<xtfw::Machine>(xtFwRomPath());
    if (!m->ok) {
        fail(why, "no firmware image");
        return nullptr;
    }
    m->cpu.write(kStore, store.data(), store.size());
    return m;
}

bool xtFwPutBank(Sh4& c, const std::vector<std::vector<uint8_t>>& stores, std::string* why) {
    const auto bytes = static_cast<size_t>(kXtPatchBytes);
    for (size_t k = 0; k < stores.size(); ++k) {
        if (stores[k].size() != bytes) return fail(why, "not a patch's store");
        c.write(kXtFwBank + static_cast<uint32_t>(k * bytes), stores[k].data(), bytes);
    }
    c.wr32(kXtFwBankWords, kXtFwBank);
    c.wr16(kXtFwBankCount, static_cast<uint16_t>(stores.size()));
    return true;
}

std::vector<std::vector<uint8_t>> xtFwBankStores(Sh4& c, size_t count) {
    const auto bytes = static_cast<size_t>(kXtPatchBytes);
    std::vector<std::vector<uint8_t>> stores(count, std::vector<uint8_t>(bytes));
    for (size_t k = 0; k < count; ++k) c.read(kXtFwBank + static_cast<uint32_t>(k * bytes), stores[k].data(), bytes);
    return stores;
}

namespace {
// The values set in the store a machine holds, the store read back
bool setOn(Sh4& c, const std::vector<XtPatchSet>& values, std::vector<uint8_t>& store, std::string* why) {
    for (const XtPatchSet& v : values)
        if (!setOne(c, v, why)) return false;
    c.read(kStore, store.data(), store.size());
    return true;
}

// The store a machine holds written as a .p00 file's bytes
bool writeOn(Sh4& c, std::vector<uint8_t>& file, std::string* why) {
    file.clear();
    if (!c.call(kToFile, { kFile, kStore }, xtfw::kStack))
        return xtFwCallFailed(why, "the firmware's file layout failed", c);
    return xtfw::runWriter(c, { kWriter, kPath, kPathText, kFile }, file, why);   // its file calls hooked (v482)
}
} // namespace

bool xtFwPatchSet(std::vector<uint8_t>& store, const std::vector<XtPatchSet>& values, std::string* why) {
    const auto m = xtFwPatchMachine(store, why);
    return m && setOn(m->cpu, values, store, why);
}

bool xtFwPatchRewrite(std::vector<uint8_t>& store, const std::vector<XtPatchSet>& values, std::vector<uint8_t>& file,
                      std::string* why) {
    file.clear();
    const auto m = xtFwPatchMachine(store, why);
    return m && setOn(m->cpu, values, store, why) && writeOn(m->cpu, file, why);
}

std::vector<XtPatchSet> xtPatchNameSets(const std::string& name) {
    std::vector<XtPatchSet> sets;
    for (int k = 0; k < kNameChars; ++k) {
        const auto at = static_cast<size_t>(k);
        sets.push_back({ kNameFirst + k, at < name.size() ? static_cast<signed char>(name[at]) : ' ' });
    }
    return sets;
}

bool xtFwPatchFile(const std::vector<uint8_t>& store, std::vector<uint8_t>& file, std::string* why) {
    file.clear();
    const auto m = xtFwPatchMachine(store, why);
    return m && writeOn(m->cpu, file, why);
}
