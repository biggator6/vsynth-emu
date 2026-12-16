// The LIBRARY page's project actions (v613; research/UI_DESIGN.md {#library-page}): the tool line's buttons pressed as
// a click presses them, the question, the new folder, the waves and Clean's options given through the pane's hooks, on
// copies of the factory project in the test's own folder; what a Save leaves read back from the folder apart from the
// model (xtProjectRead of the folder)
#include "EditorLibraryTest.h"
#include "TestWave.h"
#include "../Source/PluginLibrary.h"
#include "../Source/PluginProject.h"
#include "../Source/UiLook.h"
#include "../Source/UiPatchBox.h"

namespace {
const juce::KeyPress kDelete { juce::KeyPress::deleteKey };

// The pane's hooks answered by the check, the pane's own put back after: the question's answer and what it asked, the
// folder Save As… gets, the waves Import Wave… gets, Clean…'s options
struct Answers {
    explicit Answers(LibraryPane& p)
        : pane(p), ask(p.ask), newProject(p.chooseNewProject), waves(p.chooseWaves), clean(p.askClean) {
        pane.ask = [this](const juce::String& question, const juce::String&, std::function<void(bool)> answer) {
            asked = question;
            answer(yes);
        };
        pane.chooseNewProject = [this](auto chosen) { chosen(folder); };
        pane.chooseWaves = [this](auto chosen) { chosen(files); };
        pane.askClean = [this](auto answer) { answer(options); };
    }
    ~Answers() {
        pane.ask = ask;
        pane.chooseNewProject = newProject;
        pane.chooseWaves = waves;
        pane.askClean = clean;
    }
    Answers(const Answers&) = delete;
    Answers& operator=(const Answers&) = delete;
    LibraryPane& pane;
    decltype(LibraryPane::ask) ask;
    LibraryPane::Chooser newProject, waves;
    decltype(LibraryPane::askClean) clean;
    bool yes = false;
    juce::String asked;
    std::vector<juce::File> folder, files;
    std::optional<XtCleanOptions> options;
};

// A tool pressed as a click presses it: false where it isn't lit
bool press(LibraryPane& pane, LibraryTool tool) {
    juce::TextButton& button = pane.tool(tool);
    if (!button.isEnabled()) return false;
    button.onClick();
    return true;
}

// The file a patch's number held in the folder as the pane read it
juce::File openedPatch(const LibraryProject& project, int number) {
    const auto& file = project.opened.patches[static_cast<size_t>(number - 1)];
    return file ? project.folder.getChildFile("Patch").getChildFile(xtEditFileName(number, *file)) : juce::File();
}

XtProject readFolder(const juce::File& folder) {
    return xtProjectRead(XtProjectFolder(folder.getFullPathName().toStdString()));
}

bool marked(LibraryPane& pane) {
    return pane.line().text.contains("edited");
}

// Where the patch box says its patch is in its project (its arrows' tip), read again as the editor's timer reads it
juce::String boxSays(SynthEditor& ed) {
    const std::vector<PatchBox*> boxes = LayoutCheck::allOf<PatchBox>(ed.drawing());
    if (boxes.empty()) return {};
    boxes.front()->refresh();
    const std::vector<juce::Button*> arrows = LayoutCheck::allOf<juce::Button>(*boxes.front());
    const auto tipped = std::ranges::find_if(arrows, [](juce::Button* b) { return b->getTooltip().isNotEmpty(); });
    return tipped != arrows.end() ? (*tipped)->getTooltip() : juce::String();
}

// A patch's row selected and deleted through the list's own key
bool deleteRow(SynthEditor& ed, LibraryPane& pane, int number) {
    LibraryColumn& patches = pane.column(XtEditKind::patch);
    return pressRow(ed, patches, number, {}) && keyIn(patches.list(), kDelete);
}

// The mark while the model holds edits its folder doesn't; Save writing them, the folder as it was kept beside it
void saveChecks(SynthEditor& ed, LibraryPane& a, TestChecks& check) {
    const juce::File folder = a.project()->folder, tenth = openedPatch(*a.project(), 10);
    const juce::File before(folder.getFullPathName() + ".before");
    check(!marked(a) && !a.tool(LibraryTool::save).isEnabled(), "a project as read should have no mark, Save off");
    check(deleteRow(ed, a, 10) && marked(a) && a.tool(LibraryTool::save).isEnabled(),
          "a Delete should mark the project edited and light Save");
    check(press(a, LibraryTool::save) && !tenth.existsAsFile() && !xtProjectPatchAt(readFolder(folder), 10)
              && before.getChildFile("Patch").getChildFile(tenth.getFileName()).existsAsFile() && !marked(a)
              && !a.tool(LibraryTool::save).isEnabled(),
          "Save should take patch 010 out of the folder, keep the folder as it was beside it, and clear the mark");
    a.undo();
    check(marked(a), "Undo past a Save should mark the project edited again");
    check(press(a, LibraryTool::save) && tenth.existsAsFile() && !marked(a), "a Save of the undo should put 010 back");
}

// The patch played followed by a Save: moved, the patch box browses its new file; gone, its file as it was
void followChecks(SynthEditor& ed, VSynthEmuProcessor& p, LibraryPane& a, TestChecks& check) {
    const juce::Identifier key = modePatches(PluginMode::vsynth).browsedKey;
    LibraryColumn& patches = a.column(XtEditKind::patch);
    const std::string fifth = nameAt(a, XtEditKind::patch, 5);
    const juce::File was = openedPatch(*a.project(), 5);
    const int saves = p.library().saves;
    check(pressRow(ed, patches, 5, {}, true) && p.apvts.state[key].toString() == was.getFullPathName(),
          "a double-click on patch 005 should play it, the patch box browsing its file");
    // Copied before 001 with Option, so a file of its name is at 001 and the patch itself, followed by its identity, at 006
    check(pressRow(ed, patches, 5, {}) && dropOn(patches, patches, 1, XtEditPlace::before, true)
              && nameAt(a, XtEditKind::patch, 1) == fifth && nameAt(a, XtEditKind::patch, 6) == fifth
              && p.apvts.state[key].toString() == was.getFullPathName(),
          "patch 005 copied before 001 should move it to 006, and the patch box keep its file until a Save");
    const juce::String movedName = was.getFileName().replaceFirstOccurrenceOf("005", "006");
    const juce::File moved = a.project()->folder.getChildFile("Patch").getChildFile(movedName);
    const juce::String name = a.project()->folder.getFileName();
    const juce::String count = juce::String(libraryFilled(*a.project(), XtEditKind::patch));
    check(press(a, LibraryTool::save) && p.apvts.state[key].toString() == moved.getFullPathName()
              && moved.existsAsFile() && p.library().saves == saves + 1 && boxSays(ed) == name + ", 6 of " + count,
          "Save should move the patch box to patch 005's new file, 006, and have it list the project again");
    const juce::String left = juce::String(libraryFilled(*a.project(), XtEditKind::patch) - 1);
    check(deleteRow(ed, a, 6) && press(a, LibraryTool::save)
              && p.apvts.state[key].toString() == moved.getFullPathName() && !moved.existsAsFile()
              && boxSays(ed) == name + ", " + left + " patches",
          "with the patch played deleted and saved, the patch box should keep its file, gone, its project listed");
}

// A pane on the folder the other saved reads it again; with edits of its own it says so
void otherPaneChecks(SynthEditor& ed, LibraryPane& a, LibraryPane& b, TestChecks& check) {
    openRead(b, a.project()->folder);
    check(!nameAt(b, XtEditKind::patch, 2).empty() && deleteRow(ed, a, 2) && press(a, LibraryTool::save),
          "patch 002 deleted and saved in the first pane");
    b.waitForRead();
    check(nameAt(b, XtEditKind::patch, 2).empty(), "the second pane, on the same folder, should read it again");
    check(deleteRow(ed, b, 3) && deleteRow(ed, a, 4) && press(a, LibraryTool::save)
              && b.line().text.contains("saved from the other pane") && nameAt(b, XtEditKind::patch, 3).empty(),
          "with edits of its own, the second pane should say the other saved its folder and keep them");
}

// Save As…: the factory project, read only, saved as a project of its own; a folder there refused
void saveAsChecks(VSynthEmuProcessor& p, LibraryPane& b, Answers& answers, const juce::File& work, TestChecks& check) {
    openRead(b, factoryProject(PluginMode::vsynth));
    check(!b.tool(LibraryTool::save).isEnabled() && b.tool(LibraryTool::saveAs).isEnabled(),
          "the factory project should have Save off and Save As on");
    std::string why;
    check(!librarySave(*p.library().panes[1], &why) && why.find("read only") != std::string::npos,
          "the model's Save should refuse the factory project too, saying it is read only");
    const juce::File copy = work.getChildFile("Factory Copy.prj");
    answers.folder = { work.getChildFile("Factory Copy") };
    check(press(b, LibraryTool::saveAs) && b.line().text == copy.getFileName()
              && static_cast<int>(readFolder(copy).patches.size()) == libraryFilled(*b.project(), XtEditKind::patch)
              && p.apvts.state[libraryPaneKey(1)].toString() == copy.getFullPathName(),
          "Save As should write the project as Factory Copy.prj, the pane then on it, not read only");
    check(press(b, LibraryTool::saveAs) && b.line().colour == Look::warning && b.project()->folder == copy,
          "Save As over a folder there should be refused, said");
}

// Clean…: cancelled, nothing; with neither option, every wave no patch plays gone, one Undo
void cleanChecks(LibraryPane& a, Answers& answers, const juce::File& work, TestChecks& check) {
    openRead(a, projectCopy(work, "Clean.prj", 200));
    const auto& waves = libraryRows(*a.project(), XtEditKind::wave);
    const auto played = static_cast<int>(std::ranges::count(waves, true, &LibraryRow::played));
    const int filled = libraryFilled(*a.project(), XtEditKind::wave), edits = a.project()->edit->edits();
    answers.options = std::nullopt;
    check(press(a, LibraryTool::clean) && a.project()->edit->edits() == edits, "Clean cancelled should do nothing");
    answers.options = XtCleanOptions { false, false };
    check(played < filled && press(a, LibraryTool::clean) && marked(a)
              && libraryFilled(*a.project(), XtEditKind::wave) == played
              && std::ranges::all_of(libraryRows(*a.project(), XtEditKind::wave),
                                     [](const LibraryRow& r) { return r.played || !r.filled; }),
          "Clean with neither option should leave only the waves some patch plays");
    a.undo();
    check(libraryFilled(*a.project(), XtEditKind::wave) == filled, "one Undo should take the clean back");
}

// New: asked first while there are edits, No keeping them
void newChecks(SynthEditor& ed, VSynthEmuProcessor& p, LibraryPane& a, Answers& answers, TestChecks& check) {
    check(deleteRow(ed, a, 1), "patch 001 deleted");
    answers.yes = false;
    check(press(a, LibraryTool::newProject) && answers.asked == "Drop the unsaved edits to Clean.prj?" && marked(a),
          "New with edits should ask first, and No keep them");
    answers.yes = true;
    check(press(a, LibraryTool::newProject) && a.line().text == "New project"
              && libraryFilled(*a.project(), XtEditKind::patch) == 0 && !a.tool(LibraryTool::save).isEnabled()
              && a.tool(LibraryTool::saveAs).isEnabled() && p.apvts.state[libraryPaneKey(0)].toString().isEmpty(),
          "Yes should make a new project of no files, saved with Save As alone");
    answers.asked = juce::String();
    answers.yes = false;
    check(press(a, LibraryTool::newProject) && answers.asked.isEmpty() && a.line().text == "New project",
          "New over a project with no edits should not ask");
}

// Import Wave… at the empty numbers from the wave column's selection, several one edit, refused whole
void importChecks(SynthEditor& ed, LibraryPane& a, Answers& answers, const juce::File& work, TestChecks& check) {
    const juce::File in = work.getChildFile("Import");
    check(in.createDirectory().wasOk(), "a folder for the waves to import made");
    answers.files = { writeTestWave(in, 1), writeTestWave(in, 2) };
    const auto filledAt = [&](std::initializer_list<int> numbers) {
        return std::ranges::all_of(numbers, [&](int n) { return !nameAt(a, XtEditKind::wave, n).empty(); });
    };
    check(press(a, LibraryTool::importWave) && filledAt({ 1, 2 }) && libraryFilled(*a.project(), XtEditKind::wave) == 2,
          "two waves imported with none selected should land at 001 and 002");
    check(press(a, LibraryTool::undo) && libraryFilled(*a.project(), XtEditKind::wave) == 0,
          "one Undo should take both back");
    check(press(a, LibraryTool::importWave) && pressRow(ed, a.column(XtEditKind::wave), 2, {})
              && press(a, LibraryTool::importWave) && filledAt({ 1, 2, 3, 4 }),
          "imported again with 002 selected, they should land at the next empty numbers, 003 and 004");
    check(pressRow(ed, a.column(XtEditKind::wave), 10, {}) && press(a, LibraryTool::importWave)
              && filledAt({ 10, 11 }) && libraryFilled(*a.project(), XtEditKind::wave) == 6,
          "imported with the empty 010 selected, they should land at 010 and 011");
    const juce::File bad = in.getChildFile("not a wave.wav");
    check(bad.replaceWithText("not a wave"), "a file that isn't a wave written");
    answers.files = { answers.files.front(), bad };
    check(press(a, LibraryTool::importWave) && a.line().colour == Look::warning
              && a.line().text.contains("not a wave.wav") && libraryFilled(*a.project(), XtEditKind::wave) == 6,
          "a file the XT's loader refuses should be said by name, and none of the files taken");
}
} // namespace

void libraryFileChecks(SynthEditor& ed, VSynthEmuProcessor& p, LibraryPane& a, LibraryPane& b, const juce::File& work,
                       TestChecks& check) {
    Answers answersA(a), answersB(b);
    openRead(a, projectCopy(work, "File A.prj", 510));
    saveChecks(ed, a, check);
    followChecks(ed, p, a, check);
    otherPaneChecks(ed, a, b, check);
    saveAsChecks(p, b, answersB, work, check);
    cleanChecks(a, answersA, work, check);
    check(deleteRow(ed, a, 2), "patch 002 deleted");
    LibraryPage fresh(p);
    check(fresh.pane(0).project() == a.project() && marked(fresh.pane(0))
              && namesAt(fresh.pane(0), XtEditKind::patch, 1, 3) == namesAt(a, XtEditKind::patch, 1, 3),
          "a new page, as a new editor window makes, should show the pane's project with its edits");
    newChecks(ed, p, a, answersA, check);
    importChecks(ed, a, answersA, work, check);
}
