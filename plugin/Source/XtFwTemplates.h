#pragma once
// The XT's eight sampling templates (v725; HARDWARE_FIRMWARE.md {#sampler-templates}): rom.2's factory eight, and a
// project's "V-Synth Template.s00", made, read and written by rom.2's own routines in the interpreter.  A template is a
// name of eight characters and the SAMPLING screen's settings whole.  Needs xtFwOpen.  Not for the audio thread.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

inline constexpr size_t kXtTemplates = 8, kXtTemplateName = 8;
inline constexpr int kXtTemplateFirst = 0x4f8;    // [FW 0x897a167c] the IDs a template holds past its name: Sampling Type
inline constexpr size_t kXtTemplateValues = 26;   // to 0x511, those the plugin has no use for with them

struct XtTemplate {
    std::string name;   // less its trailing spaces
    std::array<int, kXtTemplateValues> values {};
    int& at(int id) { return values.at(static_cast<size_t>(id - kXtTemplateFirst)); }
    int at(int id) const { return values.at(static_cast<size_t>(id - kXtTemplateFirst)); }
    bool operator==(const XtTemplate&) const = default;
};
using XtTemplates = std::array<XtTemplate, kXtTemplates>;

// The file a project keeps them in [FW 0x897a7d00]
inline constexpr char kXtTemplateFile[] = "V-Synth Template.s00";
// The eight as Factory Reset leaves them; none (and why) if a routine fails
std::optional<XtTemplates> xtFwFactoryTemplates(std::string* why = nullptr);
// The eight of a project's file; none (and why) for one rom.2 refuses, or cut short
std::optional<XtTemplates> xtFwReadTemplates(const std::vector<uint8_t>& file, std::string* why = nullptr);
// The eight as a project's file; a value out of its range is held to it, as rom.2's setter does
std::optional<std::vector<uint8_t>> xtFwWriteTemplates(const XtTemplates& templates, std::string* why = nullptr);

#ifdef XT_FILES_MAIN
class XtDiskImage;
// xt_files' line of them (XtFwTemplatesCheck.cpp): how many came out wrong
int xtTemplatesCheck(const std::string& rom, const XtDiskImage& disk);
#endif
