// D's patch box: see UiPatchBox.h (v601).
#include "UiPatchBox.h"
#include "PluginFactoryBank.h"
#include "PluginLibrary.h"
#include "PluginPatchInit.h"
#include "PluginPatchSave.h"
#include "UiLook.h"
#include "UiParts.h"
#include <algorithm>
#include <array>
#include <optional>

namespace {
// Where each part sits, left to right, in the drawing's units (UI_DESIGN.md, "The patch box")
constexpr int kBrowseW = 76, kPatchTagW = 56, kArrowW = 18, kArrowH = 14, kButtonH = 26, kNoteH = 11, kMarkW = 10;
constexpr int kSaveW = 56, kInitW = 44, kTagGap = 6;
constexpr const char* kNotLoaded = "Not loaded";
constexpr float kMark = 3.5f;   // the menu mark's half width
constexpr const char* kInitTitle = "INITIALIZE PATCH";   // [FW] the XT's own words over its PATCH Init's EXECUTE
constexpr const char* kKitInitTitle = "INITIALIZE RHYTHM KIT";   // [FW] and over its RHYTHM Init's
constexpr const char* kInitRun = "Execute";               // INIT's one choice, as the XT's window's EXECUTE
constexpr auto kOpen = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                       | juce::FileBrowserComponent::canSelectDirectories;

// A mode's patches: what Browse… asks for, the name and note shown, the save (v602) and the project's (v603): none for
// the VC-2's, whose patches rom.4 writes; the PATCH Init (v473): none for the VC-2's (v474, the user's "vc-2 mode doesn't
// need an init").  Their files' extension and where the session keeps the one browsed are PluginProject.h's
// modePatches, and their load browsePatch (PluginFactoryBank.h), from v659.
struct PatchKind {
    const char* title;
    juce::String (*name)(const VSynthEmuProcessor&);
    juce::String (*note)(const VSynthEmuProcessor&);
    // v703: the processor's own, as a wave from outside goes to its encode pool to be written
    bool (*save)(VSynthEmuProcessor&, const juce::String&, const juce::File&, std::string*);
    bool (*saveProject)(VSynthEmuProcessor&, const juce::File&, const juce::File&, ProjectSaved&, std::string*);
    bool (*init)(VSynthEmuProcessor&, std::string*);
};

// In PluginMode's order
constexpr std::array<PatchKind, 2> kPatchKinds { {
    { "Load a V-Synth patch, or a project's folder", [](const VSynthEmuProcessor& p) { return p.getPatchName(); },
      [](const VSynthEmuProcessor& p) { return p.getPatchNote(); }, savePatchInProject, saveProject, initPatch },
    { "Load a VC-2 patch, or a project's folder", [](const VSynthEmuProcessor& p) { return p.vc2PatchName(); },
      [](const VSynthEmuProcessor&) { return juce::String(); }, nullptr, nullptr, nullptr },
} };

const PatchKind& patchKindOf(PluginMode mode) { return kPatchKinds[static_cast<size_t>(mode)]; }

using Parts = std::initializer_list<juce::Component*>;
} // namespace

PatchBox::PatchBox(VSynthEmuProcessor& p)
    : processor_(p), prev_("previous patch", 0.5f, Look::text), next_("next patch", 0.0f, Look::text) {
    Look::setTextLook(patchName_, Look::sans(13.0f, "Semibold"), Look::text, juce::Justification::centredLeft);
    Look::setTextLook(patchNote_, Look::sans(10.0f), Look::warning, juce::Justification::centredLeft);
    Look::setTextLook(projectLine_, Look::sans(10.0f), Look::muted, juce::Justification::centredLeft);
    patchNote_.setMinimumHorizontalScale(0.5f);
    projectLine_.setMinimumHorizontalScale(0.5f);
    patchName_.setMinimumHorizontalScale(0.5f);   // v473: as the lines under it, where the buttons beside it leave less
    patchName_.setInterceptsMouseClicks(false, false);   // a click on the name is the box's: the project's menu
    browse_.onClick = [this] { choose(); };
    save_.onClick = [this] { save(); };
    init_.onClick = [this] { askInit(); };
    prev_.onClick = [this] { step(-1); };
    next_.onClick = [this] { step(1); };
    prev_.getProperties().set(Look::editorsOwn, true);   // the editor's own, no parameter's (LayoutCheck's walk)
    next_.getProperties().set(Look::editorsOwn, true);
    for (juce::Component* c : Parts { &patchNote_, &projectLine_ }) addChildComponent(c);
    for (juce::Component* c : Parts { &patchName_, &browse_, &prev_, &next_ }) addAndMakeVisible(c);
    addChildComponent(save_);
    addChildComponent(init_);
    rhythm_.onChoose = [this](bool rhythm) { setRhythm(rhythm); };
    addChildComponent(rhythm_);
    renamer_.onName = [this](const juce::String& name) { nameKit(name); };
    addChildComponent(renamer_);
    setMode(mode_);
}

void PatchBox::setMode(PluginMode mode) {
    mode_ = mode;
    browsed_ = juce::File();
    project_ = {};
    save_.setVisible(patchKindOf(mode_).save != nullptr);
    init_.setVisible(patchKindOf(mode_).init != nullptr);
    rhythm_.setVisible(mode_ == PluginMode::vsynth);
    resized();
    refresh();
}

// INIT: Execute under the XT's own words, run when chosen.  Told nothing once the box is gone.
void PatchBox::askInit() {
    if (!patchKindOf(mode_).init) return;
    juce::PopupMenu menu;
    menu.addSectionHeader(rhythm() ? kKitInitTitle : kInitTitle);
    menu.addItem(1, kInitRun);
    const juce::Component::SafePointer<PatchBox> box(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&init_), [box](int chosen) {
        if (box != nullptr && chosen > 0) box->initialize();
    });
}

void PatchBox::initialize() {
    const PatchKind& kind = patchKindOf(mode_);
    std::string why;
    if (rhythm()) return said(PluginKitTools::init(processor_, &why), kKitInitTitle, why);
    const bool done = !kind.init || kind.init(processor_, &why);
    said(done, kInitTitle, why);
}

void PatchBox::said(bool done, const juce::String& title, const std::string& why) {
    if (!done) juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, title, juce::String(why));
    refresh();
}

bool PatchBox::rhythm() const { return mode_ == PluginMode::vsynth && PluginKits::playing(processor_) != 0; }

void PatchBox::setRhythm(bool rhythm) {
    followBrowsed();
    std::string why;
    const auto turn = rhythm ? PluginKits::enter : PluginKits::leave;
    said(turn(processor_, project_.project, &why), rhythm ? "Rhythm mode" : "Patch mode", why);
}

// The mode's save, from the menu Save… opens (UiPatchSave.h): over the browsed patch's file, or as a file chosen,
// offered in its project's Patch folder; the file written becomes the patch browsed.  Told nothing once the box is gone.
void PatchBox::save() {
    const PatchKind& kind = patchKindOf(mode_);
    if (!kind.save) return;
    const juce::File folder = browsed_ != juce::File() ? browsed_.getParentDirectory() : processor_.lastPatchFolder();
    const juce::Component::SafePointer<PatchBox> box(this);
    PatchSaving s { browsed_, folder, kind.name(processor_), modePatches(mode_).extension,
                    [box, save = kind.save](const juce::String& name, const juce::File& f, std::string* why) {
                        return box != nullptr && save(box->processor_, name, f, why);
                    },
                    [box, property = modePatches(mode_).browsedKey](const juce::File& f) {
                        if (box == nullptr) return;
                        box->processor_.apvts.state.setProperty(property, f.getFullPathName(), nullptr);
                        box->refresh();
                    } };
    if (kind.saveProject)
        s.saveProject = [box, save = kind.saveProject, own = browsed_](const juce::File& dest, ProjectSaved& r,
                                                                         std::string* why) {
            return box != nullptr && save(box->processor_, own, dest, r, why);
        };
    if (rhythm()) s.kits = kitSaves();
    showPatchSaveMenu(save_, s, chooser_);
}

// The patch the session says was browsed, and its project, listed again only when it changes; with none, the mode's
// factory bank (v659), sought until it's there and while it is
void PatchBox::followBrowsed() {
    const ModePatches& m = modePatches(mode_);
    const juce::String path = processor_.apvts.state[m.browsedKey].toString();
    const juce::File file = path.isEmpty() ? juce::File() : juce::File(path);
    const ProjectPatches& was = project_.project;
    const bool bankThere = !was.patches.isEmpty() && was.project.isDirectory();
    const int saves = processor_.library().saves;
    if (file == browsed_ && saves == saves_ && (file != juce::File() || bankThere)) return;
    browsed_ = file;
    saves_ = saves;
    project_ = listedProject(file == juce::File() ? projectAt(factoryProject(mode_), m.extension)
                                                  : projectOf(file, m.extension));
}

void PatchBox::refresh() {
    const PatchKind& kind = patchKindOf(mode_);
    followBrowsed();
    const bool kit = rhythm();
    const juce::String patch = kind.name(processor_);
    const juce::String name = kit ? kitLabel(PluginKits::playing(processor_)) + "  " + patch.trim() : patch;
    Look::showText(patchName_, name.isNotEmpty() ? name : juce::String("No patch loaded"),
                   name.isNotEmpty() ? Look::text : Look::muted);
    // What the patch asks for that isn't here (its waves, an OSC's external input), under its name; else its project
    const juce::String note = kind.note(processor_);
    patchNote_.setText(note.isNotEmpty() ? "not here: " + note : juce::String(), juce::dontSendNotification);
    const bool listed = !project_.project.patches.isEmpty();   // v659: a bank none of whose patches is browsed, too
    const PatchLister& list = patchLister(kit);
    const std::optional<int> at = list.at(processor_, project_);
    const juce::String where = list.where(project_, at);
    projectLine_.setText(listed ? where : juce::String(), juce::dontSendNotification);
    prev_.setEnabled(patchToward(list, project_, at, -1).has_value());
    next_.setEnabled(patchToward(list, project_, at, 1).has_value());
    const juce::String noKit = projectName(project_.project) + " holds no Rhythm Kit (patches 493 to 512)";
    const bool anyKit = std::ranges::find(project_.kits, true) != project_.kits.end();
    rhythm_.show(kit, anyKit ? juce::String() : noKit);
    prev_.setTooltip(where);
    next_.setTooltip(where);
    const bool noted = note.isNotEmpty();
    if (noted == noted_ && listed == listed_) return;
    noted_ = noted;
    listed_ = listed;
    patchNote_.setVisible(noted_);
    projectLine_.setVisible(listed_ && !noted_);
    resized();
    repaint();
}

void PatchBox::resized() {
    auto box = getLocalBounds().reduced(4, 0);
    if (save_.isVisible()) save_.setBounds(box.removeFromRight(kSaveW).withSizeKeepingCentre(kSaveW, kButtonH));
    browse_.setBounds(box.removeFromRight(kBrowseW).withSizeKeepingCentre(kBrowseW, kButtonH));
    if (init_.isVisible()) init_.setBounds(box.removeFromRight(kInitW).withSizeKeepingCentre(kInitW, kButtonH));
    next_.setBounds(box.removeFromRight(kArrowW).withSizeKeepingCentre(kArrowW, kArrowH));
    prev_.setBounds(box.removeFromRight(kArrowW).withSizeKeepingCentre(kArrowW, kArrowH));
    rhythm_.setBounds(box.removeFromLeft(kPatchTagW).withTrimmedRight(kTagGap));
    auto lines = box.withTrimmedRight(4).reduced(0, 2);
    if (noted_ || listed_) {
        const auto under = lines.removeFromBottom(kNoteH);
        patchNote_.setBounds(under);
        projectLine_.setBounds(under);
    }
    menuMark_ = lines.removeFromRight(kMarkW);
    patchName_.setBounds(lines);
}

void PatchBox::paint(juce::Graphics& g) {
    const auto whole = getLocalBounds();
    Ui::fillRounded(g, whole.toFloat(), Look::panel, 6.0f);
    if (!rhythm_.isVisible())
        Ui::drawText(g, "PATCH", whole.withTrimmedLeft(12).withWidth(kPatchTagW), { Look::mono(11.0f), Look::muted });
    if (!listed_) return;
    const auto c = menuMark_.toFloat().getCentre();   // the name opens the project's menu: a mark that it does
    juce::Path mark;
    mark.addTriangle(c.x - kMark, c.y - kMark / 2, c.x + kMark, c.y - kMark / 2, c.x, c.y + kMark / 2);
    g.setColour(Look::label);
    g.fillPath(mark);
}

void PatchBox::mouseUp(const juce::MouseEvent& e) {
    if (patchName_.getBounds().contains(e.getPosition()) || menuMark_.contains(e.getPosition())) showMenu();
}

juce::PopupMenu PatchBox::projectMenu() {
    const PatchLister& list = patchLister(rhythm());
    const std::optional<int> at = list.at(processor_, project_);
    juce::PopupMenu menu;
    if (mode_ == PluginMode::vsynth) addCopy(menu);
    menu.addSectionHeader(projectName(project_.project));
    for (int i = 0; i < list.count(project_); ++i)
        menu.addItem(i + 1, list.name(project_, i), list.here(project_, i), at == i);
    if (rhythm()) addKitTools(menu);
    return menu;
}

void PatchBox::showMenu() {
    if (!listed_) return;
    const PatchLister& list = patchLister(rhythm());
    const auto options = juce::PopupMenu::Options().withTargetComponent(&patchName_).withMaximumNumColumns(1);
    const juce::Component::SafePointer<PatchBox> box(this);
    projectMenu().showMenuAsync(options, [box, &list, shown = project_](int chosen) {
        if (box == nullptr || chosen <= 0) return;
        std::string why;
        const bool done = list.load(box->processor_, shown, chosen - 1, &why);
        box->said(done, kNotLoaded, why);
    });
}

void PatchBox::step(int by) {
    const PatchLister& list = patchLister(rhythm());
    const auto to = patchToward(list, project_, list.at(processor_, project_), by);   // v659: from none, ▶ the first
    if (!to) return;
    std::string why;
    const bool done = list.load(processor_, project_, *to, &why);
    said(done, kNotLoaded, why);
}

void PatchBox::load(const juce::File& patch) {
    browsePatch(processor_, patch);
    refresh();
}

// A patch of the mode's own, or a project's folder: its first patch, and the project to browse
void PatchBox::choose() {
    chooser_ = std::make_unique<juce::FileChooser>(patchKindOf(mode_).title, processor_.lastPatchFolder(),
                                                   juce::String("*.") + modePatches(mode_).extension);
    chooser_->launchAsync(kOpen, [this](const juce::FileChooser& fc) {
        const juce::File chosen = fc.getResult();
        const juce::String extension = modePatches(mode_).extension;
        if (chosen.existsAsFile()) return load(chosen);
        if (!chosen.isDirectory()) return;
        const ProjectPatches p = projectAt(chosen, extension);
        if (const int kit = rhythm() ? firstKit(p) : 0; kit != 0) {   // v732: in Rhythm mode its first kit, if it has one
            std::string why;
            const bool done = PluginKits::load(processor_, p, kit, &why);
            return said(done, kNotLoaded, why);
        }
        if (!p.patches.isEmpty()) return load(p.patches.getFirst());
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "No patches",
                                               chosen.getFileName() + " holds no ." + extension
                                                   + " patches, in itself or in a Patch folder");
    });
}
