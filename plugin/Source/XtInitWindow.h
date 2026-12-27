#pragma once
// An initialize window on rom.2 as xt_files runs it (v473's PATCH Init; v735, out of XtPatchInitCheck.cpp for the RHYTHM
// Init's check): the start-up's 16 parts' patches made, chosen ones then an image patch, and the window's own button
// callback pressed.  XT_FILES_MAIN builds only.
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include "XtPatchInitWindow.h"
#include <cstdint>
#include <string>
#include <vector>

// A machine with the parts' patches made, the callback's other calls hooked to `asked`, the patches of `parts` `over`
struct XtInitWindow {
    static constexpr int kParts = 16;
    static constexpr uint16_t kCancel = 0, kExecute = 1;
    xtfw::Machine m { xtFwRomPath() };
    XtInitAsked asked;
    bool ok = false;

    // `onButton`: the window's button callback
    XtInitWindow(uint32_t onButton, const std::vector<uint8_t>& over, const std::vector<int>& parts = { 0 })
        : callback(onButton) {
        Sh4& c = m.cpu;
        if (!m.ok || !c.call(kMakeParts, { 1 }, xtfw::kStack)) return;
        asked.hook(c, kCalls);
        for (const int part : parts) put(part, over);
        ok = true;
    }
    bool press(uint16_t button) {
        m.cpu.wr16(kButton, button);
        return m.cpu.call(callback, { kButton }, xtfw::kStack);
    }
    void put(int part, const std::vector<uint8_t>& s) { m.cpu.write(storeAt(part), s.data(), s.size()); }
    // Part `part`'s patch as it is now
    std::vector<uint8_t> store(int part) {
        std::vector<uint8_t> s(static_cast<size_t>(kXtPatchBytes));
        m.cpu.read(storeAt(part), s.data(), s.size());
        return s;
    }

private:
    // [FW] the start-up's making of the 16 parts' patches (r4 not 0: no lock asked), the part table its objects are found
    // by (+0 the flag, +4 the patch), and what an EXECUTE calls past the init: the patch's change (part, 1), the
    // screen's refresh and its move to the edit screen; CANCEL's close
    static constexpr uint32_t kMakeParts = 0x89478510, kPartTable = 0x897a0fc8;
    static constexpr XtInitCalls kCalls { 0x8947e270, 0x893716b0, 0x89372450, 0x893724a0 };
    static constexpr uint32_t kButton = xtfw::kSamp + 0x4000;   // the button's word, where the callback reads it
    uint32_t callback;
    // Where a part's patch is in the interpreter's memory, as the part table's object points at it
    uint32_t storeAt(int part) { return m.cpu.rd32(m.cpu.rd32(kPartTable + 4u * static_cast<uint32_t>(part)) + 4); }
};

// The first of the image's patches that reads, for a part to hold before the init
inline std::vector<uint8_t> xtInitImagePatch(const XtDiskImage& disk) {
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Patch")) {
        const std::vector<uint8_t> bytes = disk.read(e);
        XtPatchFile p;
        if (xtPatchRead(bytes.data(), bytes.size(), p)) return p.store;
    }
    return {};
}
