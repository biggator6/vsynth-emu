// The sampler's templates, kept, and a project's (PluginSamplingTemplates.h, v725)
#include "PluginSamplingTemplates.h"
#include "PluginAppFolder.h"
#include "PluginProject.h"
#include "PluginSampling.h"
#include "XtFirmware.h"
#include <string>

namespace {
const char* const kChosenKey = "samplingTemplate";   // from 1, as the XT counts them; and each one's, its number after
constexpr int kMetroType = 0x50a;                    // [FW 0x897a167c]
constexpr char kFirstLetter = ' ', kLastLetter = '~';

juce::String keyOfTemplate(size_t t) {
    return kChosenKey + juce::String(static_cast<int>(t) + 1);
}

// "0 3 ... 0|Resampl"
juce::String keptText(const XtTemplate& t) {
    juce::StringArray values;
    for (const int v : t.values) values.add(juce::String(v));
    return values.joinIntoString(" ") + "|" + juce::String(t.name);
}

std::optional<XtTemplate> keptTemplate(const juce::String& text) {
    const auto values = juce::StringArray::fromTokens(text.upToFirstOccurrenceOf("|", false, false), " ", "");
    if (values.size() != static_cast<int>(kXtTemplateValues)) return std::nullopt;
    XtTemplate out;
    out.name = text.fromFirstOccurrenceOf("|", false, false).toStdString();
    for (size_t i = 0; i < kXtTemplateValues; ++i) out.values[i] = values[static_cast<int>(i)].getIntValue();
    return out;
}
}

SamplingTemplates::SamplingTemplates(const XtTemplate& standIn) : made_(true) {
    const auto settings = appSettings();
    const int first = static_cast<int>(kFirst) + 1, last = static_cast<int>(kXtTemplates);
    chosen_ = static_cast<size_t>(juce::jlimit(1, last, settings->getIntValue(kChosenKey, first)) - 1);
    for (size_t t = 0; t < all_.size(); ++t) {
        const auto kept = keptTemplate(settings->getValue(keyOfTemplate(t)));
        made_ = made_ && kept.has_value();
        all_[t] = kept.value_or(standIn);
    }
    if (!made_) all_.fill(standIn);
}

void SamplingTemplates::keep(size_t t) const {
    if (made_) keepSetting(keyOfTemplate(t).toRawUTF8(), keptText(all_[t]));
}

void SamplingTemplates::put(const XtTemplates& templates) {
    all_ = templates;
    made_ = true;
    for (size_t t = 0; t < all_.size(); ++t) keep(t);
}

void SamplingTemplates::choose(size_t t) {
    chosen_ = juce::jmin(t, kXtTemplates - 1);
    keepSetting(kChosenKey, juce::String(static_cast<int>(chosen_) + 1));
}

void SamplingTemplates::set(int id, int value) {
    all_[chosen_].at(id) = value;
    keep(chosen_);
}

void SamplingTemplates::rename(const juce::String& name) {
    std::string shown;
    for (const auto letter : name.trimEnd())
        if (letter >= kFirstLetter && letter <= kLastLetter && shown.size() < kXtTemplateName)
            shown += static_cast<char>(letter);
    shown.erase(shown.find_last_not_of(' ') + 1);
    all_[chosen_].name = shown;
    keep(chosen_);
}

// ── A project's ──────────────────────────────────────────────────────────────

std::optional<XtTemplates> templatesOf(const juce::File& project, juce::String& why) {
    const auto file = fileBytesOf(project.getChildFile(kXtTemplateFile));
    if (!file) {
        why = project.getFileName() + " has no " + kXtTemplateFile;
        return std::nullopt;
    }
    std::string refused;
    auto read = xtFwReadTemplates(*file, &refused);
    if (!read) why = project.getFileName() + "'s templates won't read: " + juce::String(refused);
    return read;
}

bool templatesInto(const juce::File& project, const XtTemplates& templates, juce::String& why) {
    if (project == factoryProject(PluginMode::vsynth)) {
        why = "The factory project is read only";
        return false;
    }
    if (!project.getChildFile("Patch").isDirectory() && !project.getChildFile("Wave").isDirectory()) {
        why = project.getFileName() + " has no Patch or Wave folder, so isn't a V-Synth project";
        return false;
    }
    std::string refused;
    const auto file = xtFwWriteTemplates(templates, &refused);
    if (file && project.getChildFile(kXtTemplateFile).replaceWithData(file->data(), file->size())) return true;
    why = file ? "Couldn't write in " + project.getFullPathName() : juce::String(refused);
    return false;
}

// ── The recorder's ───────────────────────────────────────────────────────────

bool PluginSampling::readTemplates() {
    if (templates_.made() || !xtFwOpened() || templatesTried_ == xtFwRomPath()) return templates_.made();
    templatesTried_ = xtFwRomPath();
    return factoryTemplates();
}

bool PluginSampling::factoryTemplates() {
    auto factory = xtFwOpened() && !started() ? xtFwFactoryTemplates() : std::nullopt;
    if (!factory) return false;
    for (XtTemplate& t : *factory) t.at(kMetroType) = 0;   // [d-47] theirs have REC; the plugin's is asked for (d-44)
    templates_.put(*factory);
    setAll();
    return true;
}

void PluginSampling::chooseTemplate(size_t t) {
    if (t == templates_.chosen() || started()) return;
    templates_.choose(t);
    setAll();
}

void PluginSampling::renameTemplate(const juce::String& name) {
    if (readTemplates()) templates_.rename(name);
}

bool PluginSampling::loadTemplates(const juce::File& project, juce::String& why) {
    why = "Not while a take is under way";
    const auto read = started() ? std::nullopt : templatesOf(project, why);
    if (!read) return false;
    templates_.put(*read);
    setAll();
    return true;
}

bool PluginSampling::saveTemplates(const juce::File& project, juce::String& why) {
    if (readTemplates()) return templatesInto(project, templates_.all(), why);
    why = "No templates to save before the firmware is read";
    return false;
}
