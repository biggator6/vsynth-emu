// A SAMPLE edit's job (PluginSampleEdit.h, v727; out of PluginSampleEdit.cpp in v728 with the clipboard's edits): the
// waves given to rom.2's EXECUTE, what it leaves kept as a file, and what the status line says of it.  On the pool.
#include "PluginProject.h"
#include "PluginSampleEdit.h"
#include "XtFwWaveFile.h"
#include "XtProjectEdit.h"
#include <algorithm>

namespace {
constexpr char kEdited[] = " edit", kRegion[] = " region", kRegionEmpty[] = "the Edit region is empty";
constexpr char kLeftShort[] = "too little of the wave would be left";

// The edits in rom.2's order [MAN pp. 116-117]: what each does with the clipboard {#sample-edit}, the name its file has
// after the wave's own, and what two of the refusals are for it
enum class Clipboard { unused, filled, read };
struct EditKind {
    const char* name;
    Clipboard clipboard = Clipboard::unused;
    const char* kept = kEdited;   // none: the wave stays as it is
    const char* outOfRange = kRegionEmpty;
    const char* tooShort = kLeftShort;
};
constexpr std::array<EditKind, kXtWaveFunctions> kEditKinds { {
    { "Cut", Clipboard::filled },
    { "Truncate" },
    { "Copy", Clipboard::filled, nullptr },
    { "Clear", Clipboard::filled },
    { "Paste", Clipboard::read },
    { "Insert", Clipboard::read },
    { "Zero Insert", Clipboard::unused, kEdited, "no samples to put in" },
    { "LR-Mix", Clipboard::unused, kEdited, "the wave is mono already" },
    { "Trim" },
    { "Normalize" },
    { "Reverse" },
    { "Region", Clipboard::unused, kRegion, kRegionEmpty, "the Edit region is too short for a wave" },
} };
const EditKind& editKind(XtWaveFunction f) {
    return kEditKinds[static_cast<size_t>(f)];
}

// What the status line says of a refusal; one not here in the engine's own words
juce::String refusalSaid(const EditKind& kind, XtWaveRefusal refused, const std::string& why) {
    using Said = std::pair<XtWaveRefusal, const char*>;
    const std::array<Said, 4> words { {
        { XtWaveRefusal::outOfRange, kind.outOfRange },
        { XtWaveRefusal::tooShort, kind.tooShort },
        { XtWaveRefusal::clipboardEmpty, "the clipboard is empty" },
        { XtWaveRefusal::storeFull, "the wave would be longer than the XT holds" },
    } };
    const auto found = std::ranges::find(words, refused, &Said::first);
    return found == words.end() ? juce::String(why) : juce::String(found->second);
}

const juce::String kWav = "wav";
constexpr int kAnyNumber = 1;         // a number for a name whose extension alone is wanted
constexpr double kXtRate = 44100.0;   // [FW] the rate every wave of the XT's is held at (xtSynthImport)
constexpr char kConverted[] = "converted.wav";

// The wave as the OSC plays it, but for its encode, which an edit drops, by rom.2's loader and writer; from the audio
// the plugin plays where the XT's loader won't take the file (as a project's save, d-29), or would convert its rate: it
// leaves out the last frame or two of those the page shows, that the points are in
bool playedFile(const PluginPlayedWave& w, std::vector<uint8_t>& file, std::string* why) {
    XtWaveEdits edits = playedWaveEdits(w);
    edits.encode.reset();
    const std::string loadedAs = xtImportedWaveFile(kAnyNumber, w.file.getFileName().toStdString()).value_or("");
    const auto bytes = juce::exactlyEqual(w.rate, kXtRate) ? fileBytesOf(w.file) : std::nullopt;
    if (bytes && !loadedAs.empty() && xtFwWaveFile(*bytes, file, why, edits, loadedAs)) return true;
    const auto pcm = playedPcmWav(w);
    return pcm && xtFwWaveFile(*pcm, file, why, edits, kConverted);
}

// The next free slot of `folder` for an edit of `from`: its name with `kept`, once however often it is edited
juce::File editedFile(const juce::File& folder, const juce::File& from, const juce::String& kept) {
    const juce::String name = patchNameOfFile(from);
    return nextSlotFile(folder, name.endsWith(kept) ? name : name + kept, kWav);
}

// What Copy says of what it left in the clipboard; rom.2 takes one of 32 frames or fewer as empty
juce::String copiedSaid(const std::optional<std::vector<uint8_t>>& clipboard) {
    XtWaveFile read;
    if (!clipboard || !xtWaveRead(clipboard->data(), clipboard->size(), read))
        return "too few samples for the clipboard, which is empty now";
    return juce::String(static_cast<juce::int64>(read.frames)) + " samples in the clipboard";
}
} // namespace

juce::String PluginSampleEdit::said(int osc, XtWaveFunction f) {
    return "OSC " + juce::String(osc + 1) + ": " + editKind(f).name;
}

bool PluginSampleEdit::fillsClipboard(XtWaveFunction f) {
    return editKind(f).clipboard == Clipboard::filled;
}

bool PluginSampleEdit::readsClipboard(XtWaveFunction f) {
    return editKind(f).clipboard == Clipboard::read;
}

bool PluginSampleEdit::keepsFile(XtWaveFunction f) {
    return editKind(f).kept != nullptr;
}

const std::vector<uint8_t>& PluginSampleEdit::waveMade(const Job& job) {
    return job.edited.other ? *job.edited.other : job.edited.wave;
}

juce::String PluginSampleEdit::run(Job& job) {
    const XtWaveFunction function = job.edit.function;
    const juce::String who = said(job.osc, function) + ": ";
    std::string why = "the wave won't load";
    std::vector<uint8_t> wave;
    std::vector<uint8_t> other;
    if (!playedFile(job.wave, wave, &why)) return who + juce::String(why);
    if (job.other && !playedFile(*job.other, other, &why)) return who + juce::String(why);
    const Points& at = job.edit.at;
    const XtWaveEditOp op { function, at.from, at.to, at.current.value_or(0), job.edit.value };
    XtWaveEditFiles files;
    files.wave = &wave;
    files.clipboard = readsClipboard(function) ? job.clipboard.get() : nullptr;
    files.other = job.other ? &other : nullptr;
    if (!xtFwWaveEdit(files, op, job.edited, &why))
        return who + refusalSaid(editKind(function), job.edited.refused, why);
    job.went = true;
    if (!keepsFile(function)) return who + copiedSaid(job.edited.clipboard);
    const juce::File to = job.other ? editedFile(job.folder, job.other->file, kEdited)
                                    : editedFile(job.folder, job.wave.file, editKind(function).kept);
    const std::vector<uint8_t>& made = waveMade(job);
    if (!to.replaceWithData(made.data(), made.size()))
        return who + "couldn't write in " + job.folder.getFullPathName();
    job.step.after = to;
    return who + "kept as " + to.getFileName();
}
