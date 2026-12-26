#pragma once
// A LIBRARY pane (v611; research/UI_DESIGN.md {#library-page}): one project, as a card: on its title line Open… (a
// project's folder), the project's name ("read only" for the factory project, d-25; "Reading…" while it is read; why
// it isn't listed, in the warning colour) and its waves' size at the right; under it the patch column and the wave
// column (UiLibraryColumn.h).  A project is read off the message thread (libraryOpen) and taken when it is done.  A
// selection in one column lights its partners in the other and clears that column's; a double-click on a patch plays it
// as Browse… does (browsePatch), so the patch box browses that project (d-23).  The session keeps the folder a pane
// opened (libraryPaneKey), so the page opens as it was left.  Each of the page's panes is one of these, made by index.
// Its edits (v612; UiLibraryPaneEdit.cpp): a drop of a column's selection on one of its columns, from itself or the
// other pane (libraryDrop, d-22), asked first where it would put files over others (`ask`); Delete; Rename; the row's
// menu (`showMenu`) of the two; Undo (its button and Cmd-Z).  A refusal, or why a double-click plays nothing, is said on
// its title line in the warning colour until the next edit.
// Its project's actions (v613; UiLibraryPaneFile.cpp): the tool line under the title line, its buttons one table
// (LibraryTool): New, Open…, Save, Save As…, Clean…, Import Wave…, Undo; the title line's "edited" while the model holds
// edits its folder doesn't; a question (`ask`) before New or Open… drops them; Save As… (`chooseNewProject`), Import
// Wave… (`chooseWaves`) and Clean… (`askClean`) asking through hooks the checks answer.  Its project is the processor's
// (LibraryProjects), so its edits outlive the editor's window.
#include "PluginLibrary.h"
#include "PluginProcessor.h"
#include "UiLibraryColumn.h"
#include "UiMidiLearn.h"
#include <array>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <vector>

// The session's property for a pane's folder
juce::Identifier libraryPaneKey(int pane);
// The tool line's buttons, in their order (v613)
enum class LibraryTool { newProject, open, save, saveAs, clean, importWave, undo };
inline constexpr size_t kLibraryTools = 7;

class LibraryPane : public juce::Component, private juce::Timer {
public:
    LibraryPane(VSynthEmuProcessor& p, int pane);
    ~LibraryPane() override;
    LibraryPane(const LibraryPane&) = delete;
    LibraryPane& operator=(const LibraryPane&) = delete;

    // `folder`'s project read off the message thread, and the folder kept in the session; refused while one is read
    void open(const juce::File& folder);
    // A test's way in: the read waited for and taken now, as the timer would take it
    void waitForRead();
    // The project listed; none before one is read
    const LibraryProject* project() const { return project_.get(); }
    LibraryColumn& column(XtEditKind kind);
    void clearSelection();
    // What the title line says, and in which colour
    struct Line {
        juce::String text;
        juce::Colour colour;
    };
    Line line() const;
    juce::TextButton& tool(LibraryTool which) { return tools_[static_cast<size_t>(which)]; }
    std::function<void(int pane)> onSelect;   // a selection made in this pane, by its index
    std::function<void(const juce::File& folder)> onSaved;   // a Save over `folder` (v613: a pane on it reads it again)
    // How a question is put, with its yes's word, and its answer given (an alert by default; the checks' own answer)
    Ui::Ask ask;
    // How files are chosen (v613; a file dialog by default, the checks' own files): a project's folder for Open…, a new
    // project's for Save As…, the waves for Import Wave…; none chosen, nothing
    using Chooser = std::function<void(std::function<void(const std::vector<juce::File>& chosen)>)>;
    Chooser chooseProject, chooseNewProject, chooseWaves;
    // How Clean… asks for the XT's two options (a window by default); none: cancelled
    std::function<void(std::function<void(std::optional<XtCleanOptions>)>)> askClean;
    // A project's folder that's opened again if this pane shows it with no edits, after the other pane's Save over it
    void savedElsewhere(const juce::File& folder);
    // How the row's menu is shown (a pop-up by default; the checks pick its item)
    MidiLearn::Menus::Shower showMenu;
    // The row menu's items, by their ids
    static constexpr int kRenameItem = 1, kDeleteItem = 2, kExchangeItem = 3;
    static constexpr int kCategoryItem = 100;   // Category's (v738): No Assign's, the other fifteen after it

    void undo();
    bool keyPressed(const juce::KeyPress& key) override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void take();
    // `made` the pane's project, each column shown it before the one it showed goes (v613: a read's, or New's)
    void hold(LibraryProject made);
    // The tool line (UiLibraryPaneFile.cpp, v613): its buttons made from their table, the hooks' defaults; each
    // button's action; `then` done, asked first where it would drop unsaved edits; each button lit as its rule says
    void wireTools();
    void newProject();
    void choose();
    void save();
    void saveAs();
    void clean();
    void importWaves();
    void ifDropping(std::function<void()> then);
    void lightTools();
    void layTools(juce::Rectangle<int> line);
    // A tool's row: its label, its width on the line, its action, when it is lit; by LibraryTool's order
    struct ToolRow;
    static const ToolRow& toolRow(size_t tool);
    // A file dialog for a Chooser's default
    void launchChooser(const juce::String& title, int flags, const juce::String& patterns,
                       std::function<void(const std::vector<juce::File>&)> chosen);
    std::unique_ptr<juce::FileChooser> chooser_;
    void selected(XtEditKind kind, const std::vector<int>& numbers);
    void play(int number);
    // The edits (UiLibraryPaneEdit.cpp): wired to the columns, with the question's and the menu's defaults; a drop
    // asked of and made; Delete; Rename; the menu of the row clicked, `number`
    void wireEdits();
    void dropped(LibraryColumn& source, LibraryColumn::DropPoint at, bool option);
    void make(LibraryPane& from, const LibraryDrop& drop);
    void remove(XtEditKind kind, const std::vector<int>& numbers);
    void swapFiles(XtEditKind kind, const std::vector<int>& two);   // v730: the menu's Exchange
    void addCategories(juce::PopupMenu& menu, const std::vector<int>& held) const;   // v738
    void categorize(const std::vector<int>& numbers, int category);
    void rename(XtEditKind kind, int number, const juce::String& name);
    void menu(LibraryColumn& column, int number);
    // What the title line says besides the project's name (none: nothing); and after an edit, that and each column
    // shown the rows again, Undo's state
    void say(const std::string& said);
    void edited(const std::string& said);
    VSynthEmuProcessor& processor_;
    const int pane_;
    std::unique_ptr<LibraryProject>& project_;   // v613: the processor's, for this pane's index
    std::future<LibraryProject> reading_;
    juce::File readingFolder_;
    std::array<juce::TextButton, kLibraryTools> tools_;
    std::vector<std::unique_ptr<LibraryColumn>> columns_;
    std::string said_;
};
