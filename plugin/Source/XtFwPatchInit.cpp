// The V-Synth's PATCH Init: see XtFwPatchInit.h (v473).
#include "XtFwPatchInit.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"

using xtfile::fail;

namespace {
// [FW] rom.2's initialize: (store, name), a null name giving "INIT PATCH"
constexpr uint32_t kInit = 0x89482540, kNoName = 0;
// [FW] a Rhythm Kit's: (store, name, part), and its slots' parts, a byte each
constexpr uint32_t kKitInit = 0x89482bc0, kKitParts = 0x897a0f7a;
constexpr uint32_t kStore = xtfw::kSamp;   // where the harness puts it (XtFwMachine.h's memory, as xtFwPatchStore does)

// `init`'s store for `part`, whose number the PATCH Init doesn't take
bool initInto(xtfw::Machine& m, uint32_t init, uint32_t part, XtPatchFile& out, std::string* why) {
    out = {};
    if (!m.ok) return fail(why, "no firmware image");
    if (!m.cpu.call(init, { kStore, kNoName, part }, xtfw::kStack)) {
        if (why) *why = "the firmware's PATCH Init failed: " + m.cpu.error();
        return false;
    }
    out.store.resize(static_cast<size_t>(kXtPatchBytes));
    m.cpu.read(kStore, out.store.data(), out.store.size());
    out.name = xtPatchStoreName(out.store);
    return true;
}
} // namespace

bool xtFwPatchInit(XtPatchFile& out, std::string* why) {
    xtfw::Machine m(xtFwRomPath());
    return initInto(m, kInit, 0, out, why);
}

bool xtFwKitInit(XtKitPatches& out, std::string* why) {
    xtfw::Machine m(xtFwRomPath());
    uint32_t part = kKitParts;
    for (XtPatchFile& patch : out)
        if (!initInto(m, kKitInit, m.ok ? m.cpu.rd8(part++) : 0u, patch, why)) return false;
    return true;
}
