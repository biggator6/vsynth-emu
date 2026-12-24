// xt_files' sampling templates (v725, XT_FILES_MAIN; its main is XtFilesCheck.cpp's; XtFwTemplates.h):
//   - the factory eight against those of the disk image's Internal.prj, which Roland's factory made;
//   - each project's file read and written again: its own bytes;
//   - eights drawn over each value's range, written, their file read bit by bit by rom.2's descriptors (0x897a167c),
//     and by its reader: what was drawn both ways;
//   - a file cut short, or with a letter of its marks changed: refused.
#ifdef XT_FILES_MAIN
#include "XtFwTemplates.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include "XtProjectCheck.h"
#include <algorithm>
#include <cstdio>
#include <random>

namespace {
constexpr uint32_t kDescriptors = 0x897a167c, kDescriptorBytes = 12;   // [FW 0x89484316]
constexpr size_t kHead = 0x30, kRecord = 22;                           // [FW 0x89492660] the file's, and a template's
constexpr int kNameId = 0x4f0, kDraws = 40, kShown = 5;

// Where rom.2's descriptor of an ID puts its value in a record, and its range
struct ValueBits {
    uint32_t bit = 0, bits = 0;
    int centre = 0, least = 0, most = 0;
};

ValueBits valueBits(Sh4& c, int id) {
    const uint32_t at = kDescriptors + kDescriptorBytes * static_cast<uint32_t>(id);
    const auto half = [&c, at](uint32_t field) { return static_cast<int>(c.rd16(at + field)); };
    return { 8u * c.rd16(at) + c.rd8(at + 3), c.rd8(at + 2), half(4), half(8), half(10) };
}

// The value it has in a file's template `t`, its bits from the left
int readBits(const std::vector<uint8_t>& file, size_t t, const ValueBits& d) {
    int v = 0;
    for (uint32_t b = d.bit; b < d.bit + d.bits; ++b)
        v = 2 * v + (file[kHead + t * kRecord + b / 8] >> (7 - b % 8) & 1);
    return v - d.centre;
}

XtTemplate readTemplateBits(Sh4& c, const std::vector<uint8_t>& file, size_t t) {
    XtTemplate out;
    for (size_t i = 0; i < kXtTemplateName; ++i)
        out.name += static_cast<char>(readBits(file, t, valueBits(c, kNameId + static_cast<int>(i))));
    out.name.erase(out.name.find_last_not_of(' ') + 1);
    for (size_t i = 0; i < kXtTemplateValues; ++i)
        out.values[i] = readBits(file, t, valueBits(c, kXtTemplateFirst + static_cast<int>(i)));
    return out;
}

struct TemplatesTally {
    int own = 0, files = 0, byBits = 0, byReader = 0, taken = 0, failed = 0;
    void failure(const char* what, const std::string& why) {
        if (failed++ < kShown) std::printf("  templates, %s: %s\n", what, why.c_str());
    }
};

void tallyOwnTemplates(const std::vector<uint8_t>& file, TemplatesTally& t) {
    std::string why;
    const auto read = xtFwReadTemplates(file, &why);
    const auto again = read ? xtFwWriteTemplates(*read, &why) : std::nullopt;
    ++t.files;
    if (!again) t.failure("a project's", why);
    else t.own += *again != file;
}

XtTemplates drawTemplates(std::mt19937& r, Sh4& c) {
    const auto in = [&r](int least, int most) {
        return least + static_cast<int>(r() % static_cast<uint32_t>(most - least + 1));
    };
    XtTemplates out;
    for (XtTemplate& t : out) {
        for (int n = in(0, static_cast<int>(kXtTemplateName)); n > 0; --n) t.name += static_cast<char>(in('!', '~'));
        for (size_t i = 0; i < kXtTemplateValues; ++i) {
            const ValueBits d = valueBits(c, kXtTemplateFirst + static_cast<int>(i));
            t.values[i] = in(d.least, d.most) - d.centre;
        }
    }
    return out;
}

void tallyDrawnTemplates(std::mt19937& r, Sh4& c, TemplatesTally& t) {
    const XtTemplates want = drawTemplates(r, c);
    std::string why;
    const auto file = xtFwWriteTemplates(want, &why);
    const auto back = file ? xtFwReadTemplates(*file, &why) : std::nullopt;
    if (!back) {
        t.failure("drawn", why);
        return;
    }
    for (size_t k = 0; k < want.size(); ++k) {
        t.byReader += (*back)[k] != want[k];
        t.byBits += readTemplateBits(c, *file, k) != want[k];
    }
}

// Files rom.2 refuses, taken: cut in each of its parts, and each mark's first letter another
void tallyRefusedTemplates(const std::vector<uint8_t>& file, TemplatesTally& t) {
    for (const size_t length : { size_t { 0 }, size_t { 15 }, size_t { 31 }, size_t { 47 }, file.size() - 1 }) {
        std::vector<uint8_t> cut = file;
        cut.resize(length);
        t.taken += xtFwReadTemplates(cut).has_value();
    }
    for (const size_t mark : { 2, 16, 20 }) {
        std::vector<uint8_t> other = file;
        other[mark] ^= 1;
        t.taken += xtFwReadTemplates(other).has_value();
    }
}
} // namespace

int xtTemplatesCheck(const std::string& rom, const XtDiskImage& disk) {
    xtfw::Machine m(xtFwRomPath());
    std::string why;
    const auto factory = xtFwFactoryTemplates(&why);
    const std::vector<uint8_t> image = XtImageProject(disk).read("", kXtTemplateFile);
    const auto internal = factory ? xtFwReadTemplates(image, &why) : std::nullopt;
    if (!m.ok || !internal) {
        std::printf("sampling templates: %s\n", why.c_str());
        return 1;
    }
    TemplatesTally t;
    int unlike = 0;
    for (size_t k = 0; k < factory->size(); ++k) unlike += (*factory)[k] != (*internal)[k];
    tallyOwnTemplates(image, t);
    for (const auto& folder : xtProjectFoldersBeside(rom))
        if (const auto file = XtProjectFolder(folder).read("", kXtTemplateFile); !file.empty())
            tallyOwnTemplates(file, t);
    std::mt19937 r(1);
    for (int n = 0; n < kDraws; ++n) tallyDrawnTemplates(r, m.cpu, t);
    tallyRefusedTemplates(image, t);
    std::printf("sampling templates: %d of the factory's unlike the image's; %d files, %d unlike written again; "
                "%d drawn, %d unlike by their bits, %d by the reader; %d refused files taken, %d failed\n",
                unlike, t.files, t.own, kDraws * static_cast<int>(kXtTemplates), t.byBits, t.byReader, t.taken,
                t.failed);
    return unlike + t.own + t.byBits + t.byReader + t.taken + t.failed;
}
#endif
