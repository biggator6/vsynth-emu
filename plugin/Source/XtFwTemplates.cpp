// The XT's sampling templates by rom.2's own routines: XtFwTemplates.h (v725).
#include "XtFwTemplates.h"
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include "XtFwPatchMachine.h"
#include "XtFwSave.h"
#include <algorithm>
#include <initializer_list>
#include <memory>

using xtfile::fail;

namespace {
// [FW] (record, which) → the record cleared, each ID's default set, and for 0 to 7 the factory's name and values over
// them, from its table
constexpr uint32_t kMake = 0x894823e0, kPlain = kXtTemplates;
constexpr uint32_t kGet = 0x89484310, kSet = 0x89484330;   // [FW] (record, ID) → the value; (record, ID, value)
constexpr uint32_t kRecordBytes = 22, kHeadBytes = 0x30;   // [FW 0x89492390, 0x894921d6]
constexpr int kNameId = 0x4f0;                             // [FW 0x89482428] its first character's

std::unique_ptr<xtfw::Machine> templateMachine(std::string* why) {
    auto m = std::make_unique<xtfw::Machine>(xtFwRomPath());
    if (m->ok) return m;
    fail(why, "no firmware image");
    return nullptr;
}

uint32_t templateAt(size_t t) {
    return xtFwSystemObject(XtFwSystemFile::templates) + kRecordBytes * static_cast<uint32_t>(t);
}

// A routine of a record's run: its answer, or none (and why)
std::optional<uint32_t> templateCall(Sh4& c, uint32_t routine, std::initializer_list<uint32_t> args,
                                     std::string* why) {
    uint32_t r0 = 0;
    if (c.call(routine, args, xtfw::kStack, &r0)) return r0;
    xtFwCallFailed(why, "a sampling template", c);
    return std::nullopt;
}

// `count` values from ID `first` of record `t`, by rom.2's getter; fewer if it fails
std::vector<int> templateValues(Sh4& c, size_t t, int first, size_t count, std::string* why) {
    std::vector<int> out;
    while (out.size() < count) {
        const auto id = static_cast<uint32_t>(first) + static_cast<uint32_t>(out.size());
        const auto got = templateCall(c, kGet, { templateAt(t), id }, why);
        if (!got) break;
        out.push_back(static_cast<int>(*got));
    }
    return out;
}

template <class Values>
bool setTemplateValues(Sh4& c, size_t t, int first, const Values& values, std::string* why) {
    auto id = static_cast<uint32_t>(first);
    return std::ranges::all_of(values, [&](int v) {
        return templateCall(c, kSet, { templateAt(t), id++, static_cast<uint32_t>(v) }, why).has_value();
    });
}

// The object's eight records
std::optional<XtTemplates> templatesHeld(Sh4& c, std::string* why) {
    XtTemplates out;
    for (size_t t = 0; t < out.size(); ++t) {
        const std::vector<int> name = templateValues(c, t, kNameId, kXtTemplateName, why);
        const std::vector<int> values = templateValues(c, t, kXtTemplateFirst, kXtTemplateValues, why);
        if (name.size() != kXtTemplateName || values.size() != kXtTemplateValues) return std::nullopt;
        for (const int letter : name) out[t].name += static_cast<char>(letter);
        out[t].name.erase(out[t].name.find_last_not_of(' ') + 1);
        std::ranges::copy(values, out[t].values.begin());
    }
    return out;
}
} // namespace

std::optional<XtTemplates> xtFwFactoryTemplates(std::string* why) {
    const auto m = templateMachine(why);
    if (!m) return std::nullopt;
    for (size_t t = 0; t < kXtTemplates; ++t)
        if (!templateCall(m->cpu, kMake, { templateAt(t), static_cast<uint32_t>(t) }, why)) return std::nullopt;
    return templatesHeld(m->cpu, why);
}

std::optional<XtTemplates> xtFwReadTemplates(const std::vector<uint8_t>& file, std::string* why) {
    // [FW 0x894924f2] rom.2's reader answers a file cut short as read, what it lacks left as it was
    if (file.size() < kHeadBytes + kRecordBytes * kXtTemplates) {
        fail(why, "the file is cut short");
        return std::nullopt;
    }
    const auto m = templateMachine(why);
    if (!m) return std::nullopt;
    xtfw::WaveIn in = xtFwSystemIn(m->cpu, XtFwSystemFile::templates, file);
    if (!xtFwSystemRead(m->cpu, XtFwSystemFile::templates, in, why)) return std::nullopt;
    return templatesHeld(m->cpu, why);
}

std::optional<std::vector<uint8_t>> xtFwWriteTemplates(const XtTemplates& templates, std::string* why) {
    const auto m = templateMachine(why);
    if (!m) return std::nullopt;
    for (size_t t = 0; t < templates.size(); ++t) {
        const XtTemplate& from = templates[t];
        const std::string name = from.name.substr(0, kXtTemplateName);   // spaces past it, a plain record's
        if (!templateCall(m->cpu, kMake, { templateAt(t), kPlain }, why)
            || !setTemplateValues(m->cpu, t, kNameId, name, why)
            || !setTemplateValues(m->cpu, t, kXtTemplateFirst, from.values, why))
            return std::nullopt;
    }
    return xtFwSystemWritten(m->cpu, XtFwSystemFile::templates, why);
}
