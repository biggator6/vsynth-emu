// A LIBRARY pane's project actions: the tool line, New, Open…, Save, Save As…, Clean…, Import Wave… (UiLibraryPane.h,
// v613; research/UI_DESIGN.md {#library-page})
#include "UiLibraryPane.h"
#include "UiCard.h"

namespace {
using FileFlags = juce::FileBrowserComponent;
constexpr int kOpenFlags = FileFlags::openMode | FileFlags::canSelectDirectories;
constexpr int kSaveAsFlags = FileFlags::saveMode | FileFlags::canSelectFiles;
constexpr int kWaveFlags = FileFlags::openMode | FileFlags::canSelectFiles | FileFlags::canSelectMultipleItems;
constexpr int kCleanYes = 1, kToggleW = 280, kToggleH = 24;

// When a tool is lit, besides not while a project is read
bool always(const LibraryProject*) {
    return true;
}
bool opened(const LibraryProject* p) {
    return p != nullptr && p->edit.has_value();
}
bool savable(const LibraryProject* p) {
    return p != nullptr && librarySavable(*p) && libraryEdited(*p);
}
bool undoable(const LibraryProject* p) {
    return opened(p) && p->edit->edits() > 0;
}

// Clean…'s question: the XT's screen's two options (XtCleanOptions), both off as the XT starts
void askCleanByWindow(std::function<void(std::optional<XtCleanOptions>)> answer) {
    struct Asked {
        juce::AlertWindow window { "Clean Project",
                                   "Deletes the files the XT can't use and the waves no patch plays, and closes up "
                                   "the numbers.",
                                   juce::MessageBoxIconType::QuestionIcon };
        juce::ToggleButton waves { "Keep unused user waves" }, numbering { "Keep patch numbering" };
    };
    auto asked = std::make_shared<Asked>();
    for (juce::ToggleButton* toggle : { &asked->waves, &asked->numbering }) {
        toggle->setSize(kToggleW, kToggleH);
        asked->window.addCustomComponent(toggle);
    }
    asked->window.addButton("Clean", kCleanYes, juce::KeyPress(juce::KeyPress::returnKey));
    asked->window.addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    const auto done = [asked, reply = std::move(answer)](int result) {
        const XtCleanOptions options { asked->waves.getToggleState(), asked->numbering.getToggleState() };
        reply(result == kCleanYes ? std::optional<XtCleanOptions>(options) : std::nullopt);
    };
    asked->window.enterModalState(true, juce::ModalCallbackFunction::create(done), false);
}
} // namespace

struct LibraryPane::ToolRow {
    const char* label;
    int width;
    void (LibraryPane::*act)();
    bool (*lit)(const LibraryProject*);
};

const LibraryPane::ToolRow& LibraryPane::toolRow(size_t tool) {
    static constexpr std::array<ToolRow, kLibraryTools> kRows { {
        { "New", 44, &LibraryPane::newProject, always },
        { "Open...", 60, &LibraryPane::choose, always },
        { "Save", 46, &LibraryPane::save, savable },
        { "Save As...", 72, &LibraryPane::saveAs, opened },
        { "Clean...", 62, &LibraryPane::clean, opened },
        { "Import Wave...", 98, &LibraryPane::importWaves, opened },
        { "Undo", 50, &LibraryPane::undo, undoable },
    } };
    return kRows[tool];
}

void LibraryPane::wireTools() {
    for (size_t tool = 0; tool < kLibraryTools; ++tool) {
        const ToolRow& row = toolRow(tool);
        tools_[tool].setButtonText(row.label);
        tools_[tool].onClick = [this, act = row.act] { (this->*act)(); };
        addAndMakeVisible(tools_[tool]);
    }
    chooseProject = [this](auto chosen) { launchChooser("Open a V-Synth project", kOpenFlags, {}, std::move(chosen)); };
    chooseNewProject = [this](auto chosen) {
        launchChooser("Save the project as a new NAME.prj", kSaveAsFlags, {}, std::move(chosen));
    };
    chooseWaves = [this](auto chosen) {
        launchChooser("Import waves", kWaveFlags, "*.wav;*.aif;*.aiff;*.vpw", std::move(chosen));
    };
    askClean = askCleanByWindow;
}

void LibraryPane::launchChooser(const juce::String& title, int flags, const juce::String& patterns,
                                std::function<void(const std::vector<juce::File>&)> chosen) {
    chooser_ = std::make_unique<juce::FileChooser>(title, processor_.lastPatchFolder(), patterns);
    chooser_->launchAsync(flags, [reply = std::move(chosen)](const juce::FileChooser& fc) {
        const juce::Array<juce::File> results = fc.getResults();
        reply(std::vector<juce::File>(results.begin(), results.end()));
    });
}

void LibraryPane::lightTools() {
    for (size_t tool = 0; tool < kLibraryTools; ++tool)
        tools_[tool].setEnabled(!reading_.valid() && toolRow(tool).lit(project_.get()));
}

void LibraryPane::layTools(juce::Rectangle<int> line) {
    for (size_t tool = 0; tool < kLibraryTools; ++tool) {
        tools_[tool].setBounds(line.removeFromLeft(toolRow(tool).width));
        line.removeFromLeft(Card::kGap);
    }
}

void LibraryPane::ifDropping(std::function<void()> then) {
    if (project_ == nullptr || !libraryEdited(*project_)) {
        then();
        return;
    }
    juce::Component::SafePointer<LibraryPane> self(this);
    ask("Drop the unsaved edits to " + libraryName(*project_) + "?", "Drop", [self, then](bool yes) {
        if (yes && self != nullptr) then();
    });
}

void LibraryPane::newProject() {
    ifDropping([this] {
        processor_.apvts.state.setProperty(libraryPaneKey(pane_), juce::String(), nullptr);
        hold(libraryNew());
    });
}

void LibraryPane::choose() {
    juce::Component::SafePointer<LibraryPane> self(this);
    ifDropping([self] {
        self->chooseProject([self](const std::vector<juce::File>& chosen) {
            if (self != nullptr && !chosen.empty() && chosen.front().isDirectory()) self->open(chosen.front());
        });
    });
}

void LibraryPane::save() {
    if (project_ == nullptr) return;
    const XtEditState was = project_->opened;
    std::string why;
    const bool took = librarySave(*project_, &why);
    if (took) libraryAfterSave(processor_, *project_, was);
    if (took && onSaved) onSaved(project_->folder);
    edited(took ? std::string() : why);
}

void LibraryPane::saveAs() {
    juce::Component::SafePointer<LibraryPane> self(this);
    chooseNewProject([self](const std::vector<juce::File>& chosen) {
        if (self == nullptr || chosen.empty() || self->project_ == nullptr) return;
        const juce::File& named = chosen.front();
        const juce::File folder = named.hasFileExtension("prj") ? named : named.withFileExtension("prj");
        std::string why;
        const bool took = librarySaveAs(*self->project_, folder, &why);
        juce::ValueTree& session = self->processor_.apvts.state;
        if (took) session.setProperty(libraryPaneKey(self->pane_), folder.getFullPathName(), nullptr);
        self->edited(took ? std::string() : why);
    });
}

void LibraryPane::clean() {
    juce::Component::SafePointer<LibraryPane> self(this);
    askClean([self](std::optional<XtCleanOptions> options) {
        if (self == nullptr || !options || self->project_ == nullptr) return;
        std::string why;
        self->edited(libraryClean(*self->project_, *options, &why) ? std::string() : why);
    });
}

void LibraryPane::importWaves() {
    juce::Component::SafePointer<LibraryPane> self(this);
    chooseWaves([self](const std::vector<juce::File>& chosen) {
        if (self == nullptr || chosen.empty() || self->project_ == nullptr) return;
        const std::vector<int> selected = self->column(XtEditKind::wave).selected();
        std::string why;
        const bool took = libraryImport(*self->project_, chosen, selected.empty() ? 1 : selected.front(), &why);
        self->edited(took ? std::string() : why);
    });
}

void LibraryPane::savedElsewhere(const juce::File& folder) {
    if (project_ == nullptr || project_->folder != folder || reading_.valid()) return;
    if (!libraryEdited(*project_)) open(folder);
    else say("its folder was saved from the other pane: Open... it again to see that");
}
