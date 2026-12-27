// The patch box's Save…: see UiPatchSave.h (v602; Save Project As…, v603).
#include "UiPatchSave.h"
#include "PluginProject.h"
#include <vector>

namespace {
constexpr auto kSaveFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting;

void write(const PatchSaving& s, const juce::String& name, const juce::File& file) {
    std::string why;
    if (s.save(name, file, &why)) {
        s.saved(file);
        return;
    }
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Not saved",
                                           file.getFileName() + ": " + juce::String(why));
}

void saveOver(const PatchSaving& s) {
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::QuestionIcon, "Save the patch",
        "Replace " + s.own.getFileName() + " with the patch as it is now?", "Replace", "Cancel");
    juce::AlertWindow::showAsync(options, [s](int result) {
        if (result == 1) write(s, s.name, s.own);
    });
}

void saveAs(const PatchSaving& s, std::unique_ptr<juce::FileChooser>& chooser) {
    chooser = std::make_unique<juce::FileChooser>("Save the patch as", nextSlotFile(s.folder, s.name, s.extension),
                                                  "*." + s.extension);
    chooser->launchAsync(kSaveFlags, [s](const juce::FileChooser& fc) {
        const juce::File chosen = fc.getResult();
        if (chosen == juce::File()) return;
        const juce::File file = chosen.withFileExtension(s.extension);
        write(s, patchNameOfFile(file), file);
    });
}

// What a project's save wrote, and the waves the XT is writing as the plugin plays them (v703, d-29 and d-30)
juce::String reportOf(const juce::File& dest, const ProjectSaved& r) {
    juce::String text = dest.getFileName() + ": " + juce::String(r.patches) + " patches, " + juce::String(r.waves)
                        + " waves.";
    if (!r.written.isEmpty())
        text << "\n\nThe XT's own routines are writing these as the plugin plays them (the status line says when "
                "they're done): "
             << r.written.joinIntoString(", ");
    if (!r.converted.isEmpty())
        text << "\n\nThe XT can't load these files as they were, so they're written from the audio the plugin plays: "
             << r.converted.joinIntoString(", ");
    if (r.outside > 0)
        text << "\n\n" << r.outside << " of the patch palette's entries are patches of other folders, so they're empty "
             << "in this project's palette.";
    return text;
}

void saveProjectAs(const PatchSaving& s, std::unique_ptr<juce::FileChooser>& chooser) {
    const juce::File offered = s.folder.getParentDirectory().getSiblingFile(s.name + s.projectEnd);
    chooser = std::make_unique<juce::FileChooser>("Save the project as", offered, "*" + s.projectEnd);
    chooser->launchAsync(kSaveFlags, [s](const juce::FileChooser& fc) {
        const juce::File chosen = fc.getResult();
        if (chosen == juce::File()) return;
        const juce::File dest = chosen.withFileExtension(s.projectEnd);
        ProjectSaved report;
        std::string why;
        if (!s.saveProject(dest, report, &why)) {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Project not saved",
                                                   dest.getFileName() + ": " + juce::String(why));
            return;
        }
        s.saved(report.patch);
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Project saved",
                                               reportOf(dest, report));
    });
}

using Acts = std::vector<std::function<void()>>;

// `choices` onto `menu`, each item's number its act's place in `acts`, from 1
void addChoices(juce::PopupMenu& menu, const std::vector<SaveChoice>& choices, Acts& acts) {
    for (const SaveChoice& c : choices) {
        if (c.under.empty()) {
            acts.push_back(c.act);
            menu.addItem(static_cast<int>(acts.size()), c.label, c.enabled && c.act, c.ticked);
            continue;
        }
        juce::PopupMenu under;
        addChoices(under, c.under, acts);
        menu.addSubMenu(c.label, under, c.enabled, nullptr, c.ticked);
    }
}
} // namespace

void showPatchSaveMenu(juce::Component& target, const PatchSaving& s, std::unique_ptr<juce::FileChooser>& chooser) {
    const bool own = s.own.existsAsFile();
    std::vector<SaveChoice> choices = s.kits;
    if (choices.empty()) choices = {
        { own ? "Save over " + s.own.getFileName() : juce::String("Save (the patch has no file)"), own,
          [s] { saveOver(s); } },
        { "Save As...", true, [s, &chooser] { saveAs(s, chooser); } },
    };
    if (s.saveProject) choices.push_back({ "Save Project As...", true, [s, &chooser] { saveProjectAs(s, chooser); } });
    juce::PopupMenu menu;
    Acts acts;
    addChoices(menu, choices, acts);
    if (!s.more.empty()) menu.addSeparator();
    addChoices(menu, s.more, acts);
    const juce::Component::SafePointer<juce::Component> shown(&target);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target), [acts, shown](int item) {
        const auto at = static_cast<size_t>(item) - 1;   // 0, the menu let go, is past every act
        if (shown != nullptr && at < acts.size()) acts[at]();
    });
}
