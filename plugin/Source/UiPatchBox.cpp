// D's patch box: see UiPatchBox.h (v601).
#include "UiPatchBox.h"
#include "PluginFactoryBank.h"
#include "PluginLibrary.h"
#include "PluginPatchCategory.h"
#include "PluginPatchInit.h"
#include "PluginPatchSave.h"
#include "PluginVc2Project.h"
#include "PluginVc2Save.h"
#include "UiLook.h"
#include "UiParts.h"
#include "UiVc2Manage.h"
#include <algorithm>
#include <array>
#include <optional>

namespace {
// Where each part sits, left to right, in the drawing's units (UI_DESIGN.md, "The patch box")
constexpr int kBrowseW = 76, kPatchTagW = 56, kArrowW = 18, kArrowH = 14, kButtonH = 26, kNoteH = 11, kMarkW = 10;
constexpr int kSaveW = 56, kInitW = 44, kCompareW = 62, kTagGap = 6;
constexpr float kMark = 3.5f;   // the menu mark's half width
constexpr const char* kInitTitle = "INITIALIZE PATCH";   // [FW] the XT's own words over its PATCH Init's EXECUTE
constexpr const char* kKitInitTitle = "INITIALIZE RHYTHM KIT";   // [FW] and over its RHYTHM Init's
constexpr const char* kInitRun = "Execute";               // INIT's one choice, as the XT's window's EXECUTE
constexpr auto kOpen = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                       | juce::FileBrowserComponent::canSelectDirectories;

// A mode's patches: what Browse… asks for, the name and note shown, the save (v602; the VC-2's, by rom.4, v802) and the
// project's (v603; the VC-2's, v803); the PATCH Init (v473): none for the VC-2's (v474, the user's "vc-2 mode doesn't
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
    std::vector<SaveChoice> (*more)(const Vc2Managed&);   // v804: the menu's own rows, the VC-2's alone
};

// In PluginMode's order
constexpr std::array<PatchKind, 2> kPatchKinds { {
    { "Load a V-Synth patch, or a project's folder", [](const VSynthEmuProcessor& p) { return p.getPatchName(); },
      [](const VSynthEmuProcessor& p) { return p.getPatchNote(); }, savePatchInProject, saveProject, initPatch,
      nullptr },
    { "Load a VC-2 patch, or a project's folder", [](const VSynthEmuProcessor& p) { return p.vc2PatchName(); },
      [](const VSynthEmuProcessor&) { return juce::String(); }, saveVc2Patch, saveVc2Project, nullptr,
      vc2ManageRows },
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
    compare_.onClick = [this] { compare(); };
    compare_.getProperties().set(Look::editorsOwn, true);
    prev_.onClick = [this] { step(-1); };
    next_.onClick = [this] { step(1); };
    prev_.getProperties().set(Look::editorsOwn, true);   // the editor's own, no parameter's (LayoutCheck's walk)
    next_.getProperties().set(Look::editorsOwn, true);
    for (juce::Component* c : Parts { &patchNote_, &projectLine_ }) addChildComponent(c);
    for (juce::Component* c : Parts { &patchName_, &browse_, &prev_, &next_ }) addAndMakeVisible(c);
    addChildComponent(save_);
    addChildComponent(init_);
    addChildComponent(compare_);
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
    compare_.setVisible(mode_ == PluginMode::vsynth);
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
    if (patchKindOf(mode_).save) showPatchSaveMenu(save_, saving(), chooser_);
}

// While the VC-2 compares, what's saved is the edit, as the XT's PATCH Write saves it
PatchSaving PatchBox::saving() {
    const PatchKind& kind = patchKindOf(mode_);
    const juce::String name = vc2Compare_.on() ? vc2Compare_.editName() : kind.name(processor_);
    const juce::File folder = browsed_ != juce::File() ? browsed_.getParentDirectory() : processor_.lastPatchFolder();
    const juce::Component::SafePointer<PatchBox> box(this);
    PatchSaving s { browsed_, folder, name, modePatches(mode_).extension,
                    factoryProject(mode_).getFileExtension(),   // v803: the mode's projects are named as its own is
                    [box, save = kind.save](const juce::String& called, const juce::File& f, std::string* why) {
                        if (box == nullptr) return false;
                        box->vc2Compare_.end(box->processor_);
                        return save(box->processor_, called, f, why);
                    },
                    [box](const juce::File& f) {
                        if (box != nullptr) box->followSaved(f);
                    } };
    if (kind.saveProject)
        s.saveProject = [box, save = kind.saveProject, own = browsed_](const juce::File& dest, ProjectSaved& r,
                                                                         std::string* why) {
            if (box == nullptr) return false;
            box->vc2Compare_.end(box->processor_);
            return save(box->processor_, own, dest, r, why);
        };
    if (kind.more)
        s.more = kind.more({ processor_, vc2Compare_, this, browsed_, project_.project.patches, [box] {
                                if (box != nullptr) box->managed();
                            } });
    if (rhythm()) s.kits = kitSaves();
    return s;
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
    const auto category = mode_ == PluginMode::vsynth ? PluginPatchCategory::shown(processor_) : std::nullopt;
    if (file == browsed_ && saves == saves_ && (file != juce::File() || bankThere)) {
        if (category != project_.category) listCategory(project_, category);   // v738
        return;
    }
    browsed_ = file;
    saves_ = saves;
    project_ = listedProject(browsedProject(mode_, path));
    listCategory(project_, category);
}

void PatchBox::refresh() {
    const PatchKind& kind = patchKindOf(mode_);
    if (vc2Compare_.on() && !vc2Compare_.plays(processor_)) vc2Compare_.forget();   // v804: a host put another patch over it
    followBrowsed();
    const bool kit = rhythm();
    const juce::String patch = kind.name(processor_);
    const juce::String name = kit ? kitLabel(PluginKits::playing(processor_)) + "  " + patch.trim() : patch;
    Look::showText(patchName_, name.isNotEmpty() ? name : juce::String("No patch loaded"),
                   name.isNotEmpty() ? Look::text : Look::muted);
    // What the patch asks for that isn't here (its waves, an OSC's external input), under its name; else its project
    const juce::String comparing = compareLine();   // v739: said before either
    const juce::String note = comparing.isEmpty() ? kind.note(processor_) : juce::String();
    showCompare();
    patchNote_.setText(note.isNotEmpty() ? "not here: " + note : juce::String(), juce::dontSendNotification);
    const bool listed = !project_.project.patches.isEmpty();   // v659: a bank none of whose patches is browsed, too
    const PatchLister& list = patchLister(kit);
    const std::optional<int> at = list.at(processor_, project_);
    const juce::String where = list.where(project_, at);
    projectLine_.setText(comparing.isNotEmpty() ? comparing : listed ? where : juce::String(), juce::dontSendNotification);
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
    if (compare_.isVisible())
        compare_.setBounds(box.removeFromRight(kCompareW).withSizeKeepingCentre(kCompareW, kButtonH));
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

bool PatchBox::load(const juce::File& patch) {
    const bool loaded = browsePatch(processor_, patch);
    if (loaded) vc2Compare_.forget();   // v804: loading lets an edit go, as it does without Compare
    refresh();
    return loaded;
}

// A patch of the mode's own, or a project's folder: its first patch, and the project to browse
void PatchBox::choose() {
    chooser_ = std::make_unique<juce::FileChooser>(patchKindOf(mode_).title, processor_.lastPatchFolder(),
                                                   juce::String("*.") + modePatches(mode_).extension);
    chooser_->launchAsync(kOpen, [this](const juce::FileChooser& fc) {
        const juce::File chosen = fc.getResult();
        const juce::String extension = modePatches(mode_).extension;
        if (chosen.existsAsFile()) return (void)load(chosen);
        if (!chosen.isDirectory()) return;
        const ProjectPatches p = projectAt(chosen, extension);
        if (const int kit = rhythm() ? firstKit(p) : 0; kit != 0) {   // v732: in Rhythm mode its first kit, if it has one
            std::string why;
            const bool done = PluginKits::load(processor_, p, kit, &why);
            return said(done, kNotLoaded, why);
        }
        if (!p.patches.isEmpty()) return (void)load(p.patches.getFirst());
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "No patches",
                                               chosen.getFileName() + " holds no ." + extension
                                                   + " patches, in itself or in a Patch folder");
    });
}
