// The VC-2's rows of the patch box's Save... menu: see UiVc2Manage.h (v804).
#include "UiVc2Manage.h"
#include "PluginProcessor.h"

namespace {
constexpr int kRun = 1;   // a window's first button
const char* const kFrom = "FROM";
const char* const kTo = "TO";
const char* const kCopyTitle = "Copy Controller Settings";
const char* const kCopyAsks = "Writes this patch's Matrix Control sources and sensitivities into every patch from FROM "
                              "to TO.  Their destinations stay.  This can't be undone.";

void sayNotDone(const juce::String& title, const std::string& why) {
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, title, juce::String(why));
}

std::vector<SaveChoice> compareRows(const Vc2Managed& m) {
    std::vector<SaveChoice> rows;
    for (const juce::File& f : m.patches) {
        const auto hear = [m, f] {
            m.compare.begin(m.processor, f);
            m.done();
        };
        rows.push_back({ f.getFileNameWithoutExtension(), true, hear, m.compare.with() == f });
    }
    return rows;
}

void askDelete(const Vc2Managed& m) {
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::QuestionIcon, "Delete the patch",
        "Move " + m.patch.getFileName() + " to the Trash?  What's playing goes on.", "Delete", "Cancel");
    juce::AlertWindow::showAsync(options, [m](int result) {
        if (result != kRun || m.owner == nullptr) return;
        std::string why;
        if (!deleteVc2Patch(m.patch, &why)) sayNotDone("Not deleted", why);
        m.done();
    });
}

void askCopy(const Vc2Managed& m) {
    juce::StringArray names;
    for (const juce::File& f : m.patches) names.add(f.getFileNameWithoutExtension());
    auto window = std::make_unique<juce::AlertWindow>(kCopyTitle, kCopyAsks, juce::MessageBoxIconType::NoIcon);
    const int at = juce::jmax(0, m.patches.indexOf(m.patch));
    for (const char* end : { kFrom, kTo }) {
        window->addComboBox(end, names, end);
        window->getComboBoxComponent(end)->setSelectedItemIndex(at);
    }
    window->addButton("Copy", kRun);
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    const juce::Component::SafePointer<juce::AlertWindow> asked(window.get());
    const auto answered = [m, asked](int result) {
        if (result != kRun || m.owner == nullptr || asked == nullptr) return;
        const int from = asked->getComboBoxComponent(kFrom)->getSelectedItemIndex();
        const int to = asked->getComboBoxComponent(kTo)->getSelectedItemIndex();
        std::string why;
        if (!copyVc2Controllers(m.processor, vc2CopyRange(m.patches, from, to), &why)) sayNotDone("Not copied", why);
        m.done();
    };
    window.release()->enterModalState(true, juce::ModalCallbackFunction::create(answered), true);   // it deletes itself
}
} // namespace

juce::Array<juce::File> vc2CopyRange(const juce::Array<juce::File>& patches, int from, int to) {
    juce::Array<juce::File> range;
    for (int k = juce::jmin(from, to); k <= juce::jmax(from, to); ++k)
        if (juce::isPositiveAndBelow(k, patches.size())) range.add(patches[k]);
    return range;
}

std::vector<SaveChoice> vc2ManageRows(const Vc2Managed& m) {
    const bool listed = !m.patches.isEmpty(), comparing = m.compare.on(), own = m.patch.existsAsFile();
    const bool factory = listed && vc2FactoryPatch(m.patches.getFirst());
    const juce::String kept = factory ? " (not in the factory project)" : "";
    const juce::String deletes = own ? "Delete " + m.patch.getFileName() + "..." : "Delete (the patch has no file)";
    const auto back = [m] {
        m.compare.end(m.processor);
        m.done();
    };
    std::vector<SaveChoice> rows;
    if (comparing) rows.push_back({ "Back to the edited patch", true, back });
    rows.push_back({ "Compare with", listed, {}, comparing, compareRows(m) });
    rows.push_back({ kCopyTitle + ("..." + kept), listed && !factory && !comparing, [m] { askCopy(m); } });
    rows.push_back({ deletes + kept, own && !factory && !comparing, [m] { askDelete(m); } });
    return rows;
}
