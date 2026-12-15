// A firmware writer run with the OS's file calls hooked: XtFwFileOut.h (v482).
#include "XtFwFileOut.h"
#include "XtFwMachine.h"
#include <algorithm>
#include <cstring>

namespace xtfw {

namespace {
// [FW] rom.2's OS calls a writer makes: open, write, close, and the remove it calls when a write comes up short
constexpr uint32_t kOpen = 0x89484850, kWrite = 0x89484930, kClose = 0x89486d80, kRemove = 0x89484a60;
constexpr uint32_t kHandle = 3, kWritten = 1;   // the handle the open gives; the writer's answer when it wrote all

// The file the calls are on: the last one opened (one with no path if none was)
Written& current(std::vector<Written>& files) {
    if (files.empty()) files.emplace_back();
    return files.back();
}
} // namespace

std::string machineText(Sh4& c, uint32_t at) {
    std::string text;
    for (uint8_t ch = c.rd8(at); ch != 0; ch = c.rd8(++at)) text += static_cast<char>(ch);
    return text;
}

void captureWrites(Sh4& c, std::vector<Written>& files) {
    c.hook(kOpen, [&files](Sh4& s) {   // (path, mode)
        files.push_back({ machineText(s, s.r[4]), {}, false });
        s.ret(kHandle);
    });
    c.hook(kWrite, [&files](Sh4& s) {   // (handle, bytes, count): all of them taken
        std::vector<uint8_t> bytes(s.r[6]);
        s.read(s.r[5], bytes.data(), bytes.size());
        Written& file = current(files);
        file.bytes.insert(file.bytes.end(), bytes.begin(), bytes.end());
        s.ret(s.r[6]);
    });
    c.hook(kClose, [](Sh4& s) { s.ret(0); });
    c.hook(kRemove, [&files](Sh4& s) {
        current(files).removed = true;
        s.ret(0);
    });
}

bool runWriter(Sh4& c, const Writer& w, std::vector<uint8_t>& file, std::string* why) {
    file.clear();
    std::vector<Written> files;
    captureWrites(c, files);
    c.write(w.pathAt, w.path, std::strlen(w.path) + 1);
    uint32_t rc = 0;
    if (!c.call(w.at, { w.pathAt, w.arg }, kStack, &rc)) {
        if (why) *why = "the firmware's writer failed: " + c.error();
        return false;
    }
    if (std::ranges::any_of(files, &Written::removed) || rc != kWritten) {
        if (why) *why = "the firmware's writer gave the file up";
        return false;
    }
    for (const Written& f : files) file.insert(file.end(), f.bytes.begin(), f.bytes.end());
    return true;
}

} // namespace xtfw
